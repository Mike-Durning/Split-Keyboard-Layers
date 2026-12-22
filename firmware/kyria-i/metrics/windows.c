// SPDX-License-Identifier: GPL-2.0-or-later
#include "metrics/metrics.h"
#include <string.h>

// Core 1 owns the active slot. Core 0 clears each completed slot before return.
static scan_window_t windows[8];
static volatile uint32_t put, taken, skipped;
RAM_FN scan_window_t *scan_current(void) { return &windows[put & 7]; }
RAM_FN void scan_commit(void) {
    if (put - acquire(&taken) == 7) {
        skipped++;
        volatile uint32_t *clear = (volatile uint32_t *)scan_current();
        for (unsigned i = 0; i < sizeof(scan_window_t)/4; ++i) clear[i] = 0;
    } else {
        publish(&put, put + 1);
    }
}
const scan_window_t *scan_ready(void) {
    return taken == acquire(&put) ? NULL : &windows[taken & 7];
}
void scan_release(void) {
    if(game_active()) {
        typedef uint32_t __attribute__((may_alias)) word_t;
        volatile word_t *dst=(volatile word_t *)&windows[taken & 7];
        _Static_assert(sizeof(scan_window_t)%4==0,"aligned window");
        for(unsigned i=0;i<sizeof(scan_window_t)/4;i++) dst[i]=0;
    } else memset(&windows[taken & 7],0,sizeof(scan_window_t));
    publish(&taken, taken + 1);
}
uint32_t scan_skips(void) { return acquire(&skipped); }

uint32_t percentile(const scan_window_t *w, unsigned permille) {
    uint32_t need = (w->n * permille + 999) / 1000;
    for (unsigned i = 0; i < BINS; i++) {
        if (w->hist[i] >= need) return i;
        need -= w->hist[i];
    }
    return BINS;
}
