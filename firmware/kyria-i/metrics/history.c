// SPDX-License-Identifier: GPL-2.0-or-later
#include "metrics/history.h"
#include <string.h>

static record_t slots[HISTORY+2],*published[HISTORY];
record_t *metrics_live=&slots[HISTORY];
static record_t *spare=&slots[HISTORY+1];
static unsigned remaining,valid;
static uint32_t count;
bool history_ready(void) {
    if(!remaining) return true;
    unsigned n=remaining<64?remaining:64;
    remaining-=n;
    memset((uint8_t *)spare+remaining,0,n);
    return !remaining;
}
void history_commit(bool game) {
    unsigned i=++count%HISTORY;
    record_t *expired=published[i]?published[i]:&slots[i];
    if(game) {
        published[i]=metrics_live;
        metrics_live=spare;
        spare=expired;
        remaining=sizeof(record_t);
    } else {
        *expired=counters;
        published[i]=expired;
        memset(metrics_live,0,sizeof(record_t));
    }
    if(valid<HISTORY)valid++;
}
bool history_page(uint16_t *id,uint8_t page,bool newest,uint8_t *bytes) {
    uint16_t age=newest?0:(uint16_t)(count-*id);
    if(page>=PAGES || age>=valid) return false;
    *id=(uint16_t)(count-age);
    const record_t *row=published[(count-age)%HISTORY];
    memcpy(bytes,(const uint8_t *)row+page*24,24);
    return true;
}
void metrics_display(uint32_t *hz,uint32_t *peak,uint32_t *misses) {
    const record_t *row=published[count%HISTORY];
    if(!row) { *hz=*peak=*misses=0; return; }
    const uint32_t *v=row->v;
    *hz=v[ScanSpan_us]?(uint64_t)v[ScanN]*1000000/v[ScanSpan_us]:0;
    *peak=v[ScanMax_us];
    *misses=v[Missed];
}
