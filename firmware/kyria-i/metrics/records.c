// SPDX-License-Identifier: GPL-2.0-or-later
#include "metrics/metrics.h"
#include "metrics/event.h"
#include "metrics/history.h"

static uint32_t previous, begin, missed;
static bool active, from_remote, after_flash, running, deferred;
static uint32_t detected,consumed_at,transit;
void event_transit(uint32_t elapsed) {transit=elapsed;}
static unsigned edge;
static bool delay_take,delay_process;
static uint32_t process_us;
_Static_assert(PAGES<128,"split page flag");
_Static_assert(sizeof(record_t) == 24 * PAGES, "whole HID pages");

static unsigned classify(bool remote,uint32_t old,uint32_t state,uint32_t elapsed) {
    unsigned e=(state&~old)?((old&~state)?2u:0u):1u;
    INC((remote?RemoteDown:LocalDown)+e);
    if(!delay_take && detail_on() && e<2) trace_value((remote?RxTakeDown:LocalTakeDown)+e,elapsed);
    return e;
}
void k_relay(uint32_t elapsed,uint32_t old,uint32_t state) {
    measure(Consumed,elapsed);
    classify(false,old,state,elapsed);
}
void k_begin(bool remote, uint32_t timestamp, uint32_t old,uint32_t state) {
    active=true;
    from_remote=remote;
    detected=timestamp;
    transit=remote?NO_TRANSIT:0;
    consumed_at=k_now();
    measure(remote?RemoteRx:Consumed,consumed_at-detected);
    delay_take=game_active() && detail_on();
    edge=classify(remote,old,state,consumed_at-detected);
}
void k_end(void) {
    if(delay_take && edge<2) trace_value((from_remote?RxTakeDown:LocalTakeDown)+edge,consumed_at-detected);
    if(delay_process) trace_value(ProcessDown+edge,process_us);
    delay_process=delay_take=false;
    if(active) INC(NoSync);
    active=false;
}
void k_usb_prepare(unsigned ep) {
    if(active && detail_on()){
        if(edge<2) {
            if(delay_take) { process_us=k_now()-consumed_at; delay_process=true; }
            else trace_value(ProcessDown+edge,k_now()-consumed_at);
        }
        trace_usb_arm(ep,detected,from_remote,edge,consumed_at,transit);
    }
}
void k_report(bool sent) {
    trace_usb_clear();
    if (!sent) INC(UsbFailed);
    else if (active) {
        uint32_t age=k_now()-detected;
        measure(from_remote ? RemoteReports : Reports,age);
        if(detail_on() && edge<2) trace_value((from_remote?RxPutDown:LocalPutDown)+edge,age);
        active=false;
    }
}
void metrics_flash(uint32_t duration) {
    measure(FlashN, duration);
    after_flash = true;
}

void metrics_tick(uint32_t now, bool linked, uint32_t obsolete) {
    if (!running) {
        previous = begin = now;
        running = true;
        return;
    }
    trace_drain();
    INC(LoopN);
    maximum(&counters.v[LoopMax_us], now - previous);
    if (!after_flash) maximum(&counters.v[LoopNormalMax_us], now - previous);
    after_flash = false;
    previous = now;
    // Delay a whole-window copy at most once if a report is pending.
    if(active && !deferred) {deferred=true;return;}
    deferred=false;
    if(!history_ready()) return;
    const scan_window_t *w = scan_ready();
    if (!w) return;
    uint32_t *v = counters.v;
    v[LoopSpan_us] = now - begin;
    begin = now;
    const options_t *p=options_get();
    v[OptionsFlags]=p->flags;
    v[OptionsTag]=options_tag();
    v[PressPolicy]=p->press;
    v[ReleasePolicy]=p->release;
    for(int j=0;j<CUSTOM_KEYS;j++) v[OverrideN]+=!!p->overrides[j].position;
    v[TraceOverflow]+=w->trace_overflow;
    for(unsigned j=0;j<2;j++) if(w->raw[j].count) {
        counters.dist[j]=w->raw[j];
        v[TraceMask]|=1u<<j;
    }
    v[ScanStart_us] = w->start;
    v[ScanN] = w->n;
    v[ScanSpan_us] = w->span;
    bool game=game_active();
    if(game && w->n && w->hist[125]==w->n) {
        v[P50_us]=v[P95_us]=v[P99_us]=v[P999_us]=125;
    } else {
        v[P50_us] = percentile(w, 500);
        v[P95_us] = percentile(w, 950);
        v[P99_us] = percentile(w, 990);
        v[P999_us] = percentile(w, 999);
    }
    v[ScanMax_us] = w->max;
    v[NormalMax_us] = w->ordinary;
    v[Missed] = w->late;
    v[Saturated] = w->sat;
    v[ScanWork_us] = w->busy;
    v[ScanWorkMax_us] = w->peak;
    v[Depth] = w->depth;
    v[Overflow] = w->full;
    v[FlashGaps] = w->gaps;
    v[FlashMissed] = w->skipped;
    v[Mode] = mode_get();
    v[Baud] = 230400u << (v[Mode] >> 5);
    v[Linked] = linked;
    v[StaleLighting] = obsolete;
    uint32_t skipped = scan_skips();
    v[SkippedWindows] = skipped - missed;
    missed = skipped;
    history_commit(game);
    scan_release();
}
