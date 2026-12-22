// SPDX-License-Identifier: GPL-2.0-or-later
#include "gaming/controller.h"
#include "metrics/metrics.h"

// Only the USB foreground changes these. Never mutate layer state or the
// keyboard report. An unchanged full snapshot requires no USB transaction.
static axis_t x;
static controls_t controls;
static const controller_map_t *active=&installed[0];

const controller_map_t *controller_current(void) { return active; }
void controller_select(const controller_map_t *map) {
    active=map;
    x=(axis_t){0};
    controls=(controls_t){0};
}
typedef union {pad_state_t pad; uint32_t words[2];} snapshot_t;
static snapshot_t desired;
static uint32_t blocked_left,blocked_right;
static bool retry,sleeping;

static void quarantine(void) {
    blocked_left=k_hand(true);
    blocked_right=k_hand(false);
    x=(axis_t){0};
    controls=(controls_t){0};
    desired.pad=(pad_state_t){0};
}

bool controller_leave(void) {
    // Commit the mode switch only once a neutral report has been accepted.
    if(retry) controller_service();
    if(retry) return false;
    const pad_state_t released={0};
    if(!controller_usb(&released)) return false;
    quarantine();
    sleeping=retry=false;
    return true;
}

void controller_suspend(void) { sleeping=true; }

bool controller_ready(void) { return !retry && !sleeping; }

void controller_service(void) {
    if(sleeping) {
        quarantine();
        sleeping=false;
        retry=true;
    }
    if(retry) retry=!controller_usb(&desired.pad);
}

// Keep old holds out of QMK until each physical release, including spares.
// Newly pressed keys at other positions remain available immediately.
bool controller_filter(uint8_t skip[8]) {
    if(!(blocked_left|blocked_right)) return false;
    for(unsigned i=0;i<4;i++) {
        skip[i]=blocked_left>>(8*i);
        skip[i+4]=blocked_right>>(8*i);
    }
    blocked_left &= k_hand(true);
    blocked_right &= k_hand(false);
    return true;
}

RAM_FN void controller_batch(uint32_t left,uint32_t right,bool priority) {
    uint32_t start=trace_start();
    blocked_left &= left;
    blocked_right &= right;
    left &= ~blocked_left;
    right &= ~blocked_right;
    const controller_map_t *map=active;
    const uint32_t actions=controls_update(&controls,map,left,right);
    const uint8_t old=x.output,previous=x.held,held=horizontal(actions);
    uint8_t output=axis_next(&x,held,priority);
    if(!previous && held==BOTH) INC(TieBatches);
    if(output!=old) {
        INC(DirectionChanges);
        if((old==NEG && output==POS)||(old==POS && output==NEG)) INC(Reversals);
    }
    const snapshot_t next={.pad=pad_map(map,actions,output)};
    bool changed=(next.words[0]^desired.words[0]) | (next.words[1]^desired.words[1]);
    if(changed) desired=next;
    uint32_t duration=start?k_now()-start:0;
    if(changed) retry=!controller_usb(&desired.pad);
    if(start) trace_value(DirectionWork,duration);
}
