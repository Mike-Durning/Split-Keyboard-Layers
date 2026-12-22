// SPDX-License-Identifier: GPL-2.0-or-later
#include "tests/key.h"
#include "scan/scan.h"
#include "metrics/metrics.h"
#include "metrics/event.h"
#include "display/plan.h"
#include "gaming/controller.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t now;
static pad_state_t pad;
static unsigned writes;
static bool fail;
bool controller_usb(const pad_state_t *next) {
    if(fail) return false;
    pad=*next;
    writes++;
    return true;
}
static uint8_t last[8],state[8],output,layer;
static unsigned reports;
uint32_t k_hand(bool left) {
    uint32_t bits;
    memcpy(&bits,&state[left?0:4],4);
    return bits;
}
uint32_t k_now(void){return now;}
bool k_left(void){return true;}
bool k_primary(void){return true;}
uint8_t has_anykey(void){return 0;}
uint8_t has_anymod(void){return 0;}
uint8_t matrix_get_row(uint8_t row){return state[row];}
uint8_t layer_switch_get_layer(keypos_t p){(void)p;return layer;}
uint16_t keymap_key_to_keycode(uint8_t l,keypos_t p){
    return l?13:p.col==1?4:p.col==2?7:p.col==3?26:44;
}
void send_keyboard_report(void){
    uint8_t keys[6]={26,44},bits[30]={0};
    bits[3]=4;bits[5]=16;
    gaming_overlay(keys,6,false);
    gaming_overlay(bits,30,true);
    assert(keys[0]==26 && keys[1]==44 && bits[3]==4 && bits[5]==16);
    uint8_t result=0;
    for(int i=2;i<6;i++)result|=keys[i]==4?NEG:keys[i]==7?POS:0;
    assert(result==(((bits[0]>>4)&1)|((bits[0]>>6)&2)));
    output=result;
    reports++;
}
static void step(uint8_t a,uint8_t b,unsigned calls,uint8_t expected) {
    unsigned prev=reports;
    state[0]=a; state[4]=b;
    gaming_batch(last);
    assert(reports-prev==calls && output==expected);
    memcpy(last,state,sizeof state);
}
static void directions(void) {
    options_t p={.flags=DETAIL|DIRECT|REACTIVATE,.negative=4,.positive=7,.ctrl=14};
    assert(!options_valid(&p));
    p.flags=DETAIL|DIRECT;
    assert(options_valid(&p));options_apply(&p);
    step(2,2,1,NEG);step(0,2,0,NEG);step(4,2,1,BOTH);
    step(0,2,1,NEG);layer=1;step(0,0,1,0);
    step(4,0,0,0);assert(!gaming_skip(0,2));step(0,0,0,0);layer=0;
    state[1]=64;step(10,0,1,NEG);
    assert(gaming_skip(1,6) && gaming_mods()==1 && !gaming_skip(0,3));
    gaming_suspend();gaming_resume();assert(!output && !gaming_mods());
    state[1]=0;step(0,0,0,0);
    p.flags=DIRECT|ROLLOVER;
    options_apply(&p);assert(gaming_nkro());
    step(6,0,1,BOTH);step(0,0,1,0);
    options_apply(&(options_t){0});
    step(2,0,0,0);assert(!gaming_skip(0,1));step(0,0,0,0);
    uint8_t keys[6]={1,2,3,8,9,10},saved[6];
    memcpy(saved,keys,6);axis_project(keys,6,false,4,7,POS);assert(!memcmp(keys,saved,6));
    puts("Direct keyboard: duplicates, reactivation, layer change, Ctrl, resume, 6KRO, NKRO and bypass passed");
}
static void controller(void) {
    options_t p={.flags=CONTROLLER_PAD|REACTIVATE|DETAIL,.press=5,.release=5};
    assert(options_valid(&p)); options_apply(&p);
    for(unsigned side=0;side<2;side++) {
        uint8_t start=side?4:16;
        int value=side?127:-127;
        state[1]=start; gaming_batch(last);
        assert(pad.x==value);
        unsigned before=writes;
        for(int i=0;i<1000;i++) {
            state[1]=20;gaming_batch(last);assert(pad.x==-value);
            state[1]=start;gaming_batch(last);assert(pad.x==value);
        }
        assert(writes-before==2000);
        state[1]=20;gaming_batch(last);
        state[1]=20^start;gaming_batch(last);
        assert(pad.x==-value && writes-before==2001);
        state[1]=0;gaming_batch(last);assert(!pad.x);
    }
    unsigned before=writes;
    state[1]=20;gaming_batch(last);
    assert(!pad.x && writes==before);
    state[1]=4;fail=true;gaming_batch(last);assert(writes==before);
    fail=false;gaming_resume();assert(pad.x==127 && writes==before+1);
    gaming_suspend();gaming_resume();assert(!pad.x);
    state[7]=32;gaming_batch(last);assert(!pad.x && pad.buttons==1);
    fail=true; assert(!controller_leave()); assert(pad.buttons==1);
    fail=false;assert(controller_leave());assert(!pad.buttons);
    options_apply(&(options_t){0});
    state[1]=state[7]=0;gaming_batch(last);
    assert(gaming_skip(1,2) && gaming_skip(7,5) && !gaming_skip(7,1));
    gaming_batch(last);assert(!gaming_skip(1,2));
    puts("Melee 4000 atomic reversals, both directions, ties, failed send retry, suspend and neutral exit passed");
}
#if GAME_COUNT == 2
static void second_game(void) {
    options_t settings;
    assert(installed[1].id==42);
    controller_select(&installed[1]);
    memcpy(&settings,installed[1].defaults,sizeof settings);
    options_apply(&settings);
    assert(settings.press==3 && settings.release==5 && settings.overrides[0].policy==7);
    state[7]=32; gaming_batch(last); assert(pad.buttons==8);
    state[4]=8; gaming_batch(last); assert(pad.buttons==9);
    state[2]=64; gaming_batch(last); assert(pad.buttons==11);
    state[1]=16; gaming_batch(last); assert(pad.x==-127);
    state[1]=20; gaming_batch(last); assert(!pad.x && pad.buttons==11);
    state[1]=4; gaming_batch(last); assert(pad.x==127);
    memset(state,0,sizeof state);gaming_batch(last);
    assert(controller_leave());
    controller_select(&installed[0]);
    memcpy(&settings,installed[0].defaults,sizeof settings);
    options_apply(&settings);
    state[7]=32;gaming_batch(last);assert(pad.buttons==1);
    state[7]=0;gaming_batch(last);assert(controller_leave());
    options_apply(&(options_t){0});
    puts("Same engine and USB callback with two compiled games, swaps, pinned position and independent arbitration passed");
}
#else
static void second_game(void) {}
#endif
static void filters(void){
    for(unsigned i=0;i<32;i++)assert(first_edge(0xffffffffu<<i)==i);
    for(uint32_t ms=2;ms<=5;ms++){
        filter_t f={0};
        f.policy.down[1]=f.policy.up[1]=ms;
        uint32_t t=UINT32_MAX-1000,d=ms*1000;
        assert(qualify(&f,2,t,0)==2);
        assert(qualify(&f,0,t+125,0)==2);
        assert(qualify(&f,2,t+250,0)==2);
        assert(qualify(&f,0,t+d-1,0)==2);
        assert(!qualify(&f,0,t+d,0));
        assert(!qualify(&f,2,t+d+250,0));
        assert(qualify(&f,2,t+d*2,0)==2);
        assert(!qualify(&f,0,t+4*d,0));
    }
    options_t p={.flags=DETAIL,.press=3,.release=2,.overrides={{2,DEFERRED|5},{30,4}}};
    assert(options_valid(&p));options_apply(&p);
    filter_t f={0};uint32_t rev=0;
    assert(policy_read(&f.policy,&rev) && !policy_read(&f.policy,&rev));
    assert(f.policy.up[1]==133 && f.policy.down[2]==3);
    assert(qualify(&f,6,1,0)==4);
    assert(qualify(&f,6,5001,0)==6);
    assert(qualify(&f,0,5100,0)==2);
    assert(qualify(&f,0,10100,0)==0);
    p.overrides[1].position=2;assert(!options_valid(&p));
    p.overrides[1].position=1;assert(!options_valid(&p));
    puts("Independent eager edge lockouts, fast retaps, wrap, noisy switch overrides and deferred release passed");
}
static void timing(void){
    now=UINT32_MAX-30;
    k_usb_post(1);
    k_begin(false,now-25,0,4);
    now+=20;k_usb_prepare(1);now+=10;k_usb_post(2);k_usb_post(1);k_report(true);k_end();
    now+=120;k_usb_complete(2);k_usb_complete(1);trace_drain();
    assert(!counters.dist[LocalDoneDown].count);
    now+=100;k_usb_complete(1);trace_drain();
    assert(counters.dist[LocalDoneDown].peak==275 && counters.dist[WaitDown].sum==10);
    assert(counters.dist[QueueToDone].sum==220 && counters.dist[LocalPutDown].sum==55);
    k_begin(true,now-15,4,0);k_usb_prepare(2);k_usb_post(2);k_report(true);now+=400;
    k_usb_complete(2);trace_drain();assert(counters.dist[RxDoneUp].sum==415);
    k_begin(true,now,0,1);k_usb_prepare(2);k_usb_post(2);k_report(true);
    k_usb_reset(2);trace_drain();assert(counters.v[CompletionLost]==1);
    screen_plan_t cache={.initialized=true,.until=50000};
    assert(changed(&cache,4) && !changed(&cache,4) && changed(&cache,6));
    assert(!service_due(&cache,1,0,0,0,0) && service_due(&cache,50000,0,0,0,0));
    assert(service_due(&cache,1,0,1,0,1) && !service_due(&cache,1,0,0,1,1));
    puts("Completion FIFO, interleaved endpoints, resets, wrap, local and remote timing, OLED cache and bounded scheduling passed");
}
static void events(void) {
    game_event_t e;
    uint8_t *bytes=(uint8_t *)&e;
    assert(!event_read(1,1,bytes));
    options_apply(&(options_t){.flags=CONTROLLER_PAD|DETAIL,.press=5,.release=5});
    now=1023990;
    k_begin(true,now-20,4,0);event_transit(321);now+=2;
    k_usb_prepare(2);now+=2;k_usb_post(2);now+=2;k_usb_launch(2);
    k_report(true);k_end();now+=50;k_usb_complete(2);trace_drain();
    assert(event_read(1,1,bytes) && e.flags==5 && e.sequence==1 && e.frames==1);
    assert(e.take==20 && e.prepare==22 && e.post==24 && e.launch==26 && e.completion==76 && e.transit==321);
    k_begin(true,now,4,0);k_usb_prepare(2);k_usb_post(2);k_report(true);
    k_end();k_usb_complete(2);trace_drain();
    assert(event_read(1,2,bytes) && (e.flags&EVENT_INVALID));
    for(unsigned i=0;i<65540;i++)event_append(&e);
    assert(!event_read(1,6-257+65536,bytes));
    assert(event_read(1,6,bytes) && e.sequence==65542);
    assert(!event_read(2,0,bytes));
    puts("Detailed timeline stages, frame wrap, missing anchor, stale slot rejection and event ID wrap passed");
}
int main(void){directions();controller();second_game();filters();timing();events();return 0;}
