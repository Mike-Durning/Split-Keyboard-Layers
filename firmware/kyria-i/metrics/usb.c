// SPDX-License-Identifier: GPL-2.0-or-later
#include "metrics/metrics.h"
#include "metrics/event.h"
// ChibiOS serializes post, reset and completion under its system lock.
// Track each endpoint's entire FIFO including unrelated shared reports.
// Only foreground code writes the window counters.
typedef struct {
    uint32_t origin, start, post, end;
    uint8_t edge;
    bool valid,remote,game,launched;
    uint32_t take, launch, transit;
    uint16_t frame;
} stamp_t;
typedef struct { stamp_t slots[16]; unsigned put,get; bool invalid; } endpoint_t;
static endpoint_t queues[16];
static stamp_t armed,finished[32];
static volatile uint32_t produced, consumed, lost;
static uint32_t recorded, expected_ep;
#ifdef KYRIA_SIM
uint16_t game_frame_number(void) { return (k_now()/1000u)&1023; }
#endif
void trace_usb_arm(unsigned ep,uint32_t origin,bool remote,unsigned edge,uint32_t taken,uint32_t transit) {
    expected_ep=ep;
    armed=(stamp_t){.origin=origin,.start=k_now(),.remote=remote,.edge=edge,.valid=true,
        .game=game_active(),.take=taken,.transit=transit};
}
void trace_usb_clear(void) {armed.valid=false;}
void k_usb_reset(unsigned ep) {
    if(ep>=16) return;
    endpoint_t *q=&queues[ep];
    while(q->put!=q->get) if(q->slots[q->get++%16].valid) lost++;
    q->invalid=false;
}
void k_usb_post(unsigned ep) {
    if(ep>=16) return;
    endpoint_t *q=&queues[ep];
    if(q->invalid || q->put-q->get>=16) {
        q->invalid=true;
        lost++;
        return;
    }
    stamp_t *slot=&q->slots[q->put++%16];
    slot->valid=false;
    if(!armed.valid || ep!=expected_ep) return;
    *slot=armed;
    slot->post=k_now();
    armed.valid=false;
}
// Called after hardware arm, including when a previous transfer completes.
void k_usb_launch(unsigned ep) {
    if(ep>=16) return;
    endpoint_t *q=&queues[ep];
    if(q->invalid || q->get==q->put) return;
    stamp_t *s=&q->slots[q->get%16];
    if(!s->valid || !s->game) return;
    s->launch=k_now();
    s->frame=game_frame_number();
    s->launched=true;
}
void k_usb_complete(unsigned ep) {
    if(ep>=16) return;
    endpoint_t *q=&queues[ep];
    if(q->invalid || q->get==q->put) return;
    stamp_t *s=&q->slots[q->get++%16];
    if(!s->valid) return;
    if(produced-acquire(&consumed)>=32) {lost++;return;}
    s->end=k_now();
    // The pinned ChibiOS RP frame accessor exposes the bottom ten bits.
    if(s->game) s->frame=(game_frame_number()-s->frame)&1023;
    finished[produced%32]=*s;
    publish(&produced,produced+1);
}
static void save_game(const stamp_t *s) {
    uint32_t done=s->end-s->origin;
    bool valid=s->launched && s->transit!=NO_TRANSIT && done<=UINT16_MAX &&
               s->take-s->origin<=s->start-s->origin && s->start-s->origin<=s->post-s->origin &&
               s->post-s->origin<=s->launch-s->origin && s->launch-s->origin<=done;
    game_event_t event={
        .completion=done,.transit=s->transit,.take=s->take-s->origin,
        .prepare=s->start-s->origin,.post=s->post-s->origin,.launch=s->launch-s->origin,
        .frames=s->frame,.flags=s->edge|(s->remote?EVENT_REMOTE:0)|(valid?0:EVENT_INVALID)
    };
    event_append(&event);
}
void trace_drain(void) {
    uint32_t n=acquire(&lost);
    counters.v[CompletionLost]+=n-recorded;
    recorded=n;
    while(consumed!=acquire(&produced)){
        stamp_t s=finished[consumed%32];
        publish(&consumed,consumed+1);
        if(s.game) save_game(&s);
        trace_value(QueueToDone,s.end-s.post);
        if(s.edge<2) {
            trace_value(WaitDown+s.edge,s.post-s.start);
            trace_value((s.remote?RxDoneDown:LocalDoneDown)+s.edge,s.end-s.origin);
        }
    }
}
