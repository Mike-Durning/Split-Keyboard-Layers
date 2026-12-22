// SPDX-License-Identifier: GPL-2.0-or-later
#include "metrics/metrics.h"
static uint16_t limits[29] __attribute__((section(".data.kyria_bins")))={LIMITS};
// Bounded histogram with exact peak. Bin 29 is strictly above 10 ms.
static RAM_FN bool add_sample(distribution_t *d,uint32_t value) {
    unsigned lo=0,hi=29;
    while(lo<hi) {
        unsigned mid=(lo+hi)/2;
        if(value>limits[mid]) lo=mid+1;
        else hi=mid;
    }
    if(d->bins[lo]==65535 || UINT32_MAX-d->sum<value) return false;
    d->bins[lo]++;
    d->count++;
    d->sum+=value;
    maximum(&d->peak,value);
    return true;
}
RAM_FN void raw_sample(scan_window_t *w,bool down,uint32_t elapsed) {
    if(!add_sample(&w->raw[!down],elapsed)) w->trace_overflow++;
}
void trace_value(enum trace_id id,uint32_t elapsed) {
    if(!add_sample(&counters.dist[id],elapsed)) INC(TraceOverflow);
    counters.v[TraceMask]|=1u<<id;
}
void trace_link(uint32_t elapsed,bool poll,bool change,bool empty,uint32_t lag) {
    trace_value(RoundTrip,elapsed);
    trace_value(change?ChangeRoundTrip:(empty && poll?EmptyRoundTrip:OtherRoundTrip),elapsed);
    trace_value(ParseLag,lag);
}
void trace_turn(uint32_t elapsed){trace_value(Turnaround,elapsed);}
uint32_t trace_start(void){return detail_on()?k_now():0;}
void trace_finish(enum trace_id id,uint32_t start){if(start) trace_value(id,k_now()-start);}
