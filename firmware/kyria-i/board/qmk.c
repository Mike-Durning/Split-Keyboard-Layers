// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "dynamic_keymap.h"
#include "scan/scan.h"
#include "gaming/controller.h"
#include "metrics/event.h"
#include <string.h>
#include "split/link.h"
#include "metrics/metrics.h"

_Static_assert(MATRIX_ROWS == 8 && MATRIX_COLS == 7 && NUM_ENCODERS == 2, "Kyria rev3");
_Static_assert(SPLIT_HAND_PIN == 9 && USB_VBUS_PIN == 19 && DIODE_DIRECTION == COL2ROW, "pinout");
_Static_assert(DYNAMIC_KEYMAP_LAYER_COUNT == 8 && ENCODER_RESOLUTION == 2, "Vial Full");

static uint32_t local, remote, obsolete;
static bool running;
static transition_t near_key, far_key;
static bool near_ready, far_ready;
static uint8_t wheel;
static uint32_t far_transit;

bool k_primary(void) { return is_keyboard_master(); }
bool k_left(void) { return is_keyboard_left(); }
void transport_master_init(void) {}
void transport_slave_init(void) {}
void matrix_init_kb(void) { matrix_init_user(); }
void matrix_init_user(void) {}
void matrix_scan_kb(void) { matrix_scan_user(); }
void matrix_scan_user(void) {}
void matrix_slave_scan_kb(void) { matrix_slave_scan_user(); }
void matrix_slave_scan_user(void) {}
void matrix_print(void) {}
uint8_t matrix_rows(void) { return 8; }
uint8_t matrix_cols(void) { return 7; }
// Foreground only. Bits 8*(row%4)+column follow the physical switch matrix.
uint32_t k_hand(bool left) { return left==k_left() ? local : remote; }
uint8_t matrix_get_row(uint8_t row) {
    if (row >= 8) return 0;
    uint32_t side = k_hand(row < 4);
    return side >> ((row & 3) * 8);
}
bool matrix_is_on(uint8_t row, uint8_t col) {
    return col < 7 && (matrix_get_row(row) & (1u << col));
}
bool peek_matrix(uint8_t row, uint8_t col, bool raw) {
    (void)raw;
    return matrix_is_on(row, col);
}

void matrix_init(void) {
    scanner_start(k_left());
    matrix_init_kb();
}

bool k_obsolete(uint16_t code) {
    return IS_UNDERGLOW_KEYCODE(code) || IS_RGB_KEYCODE(code) || IS_RGB_MATRIX_KEYCODE(code);
}
void keyboard_post_init_user(void) {
    // Count stale assignments without rewriting a saved layout. Raw Vial
    // reads still round-trip them, execution treats them as KC_NO.
    for (int l = 0; l < 8; l++) {
        for (int i = 0; i < 56; i++)
            obsolete += k_obsolete(dynamic_keymap_get_keycode(l, i / 7, i % 7));
        for (int i = 0; i < 4; i++)
            obsolete += k_obsolete(dynamic_keymap_get_encoder(l, i / 2, i & 1));
    }
    local = 0;
    link_init();
    running = true;
    scan_enable();
}

static void deliver(void) {
    if (!near_ready) near_ready = next_transition(&keys, &near_key, &counters.v[Lost]);
    if (!far_ready) far_ready = link_get(&far_key, &wheel, &far_transit);
    // Never subtract one controller's timer from the other. The remote
    // timestamp is primary-side receipt. Preserve order within each stream.
    if (near_ready && (!far_ready || due(far_key.when, near_key.when))) {
        near_ready = false;
        if (local == near_key.state) {
            INC(Duplicates);
            if(game_active()) return;
        }
        k_begin(false, near_key.when,local,near_key.state);
        local = near_key.state;
    } else if (far_ready) {
        far_ready = false;
        if (wheel && !encoder_queue_event(k_left() ? 1 : 0, wheel == 2)) INC(LinkLost);
        if (remote != far_key.state) {
            k_begin(true, far_key.when,remote,far_key.state);
            event_transit(far_transit);
        }
        remote = far_key.state;
    }
    matrix_scan_kb();
}
static void relay(void) {
    transition_t t;
    if (link_room() && next_transition(&keys, &t, &counters.v[Lost])) {
        k_relay(k_now()-t.when,local,t.state);
        local = t.state;
        link_offer(local, 0, t.when);
    }
    uint8_t index;
    bool cw;
    if (link_room() && encoder_dequeue_event(&index, &cw)) link_offer(local, cw ? 2 : 1, 0);
    remote = link_mirror();
    matrix_slave_scan_kb();
}

// Primary and peer each get a bounded foreground pass. The matrix shadow
// follows every delivered snapshot, even spares, before any profile change.
static RAM_FN bool game_accept(void) {
    uint32_t old=local, peer=remote;
    deliver();
    if(old==local && peer==remote) return false;
    bool left=k_left();
    controller_batch(left?local:remote,left?remote:local,(options_get()->flags & REACTIVATE)!=0);
    k_end();
    return true;
}
bool game_pass(uint8_t previous[8],bool maintenance) {
    bool changed=false;
    if(k_primary()) {
        if(!controller_ready()) controller_service();
        // Publish existing work before polling or copying a history window.
        if(controller_ready() && (input_waiting() || link_pending())) changed=game_accept();
        link_step(k_now(),local,is_oled_on());
        if(!changed && controller_ready() && (maintenance || input_waiting() || link_pending())) changed=game_accept();
    } else {
        uint32_t old=local,peer=remote;
        // Make a just-qualified peer event eligible for this poll.
        relay();
        link_step(k_now(),local,is_oled_on());
        remote=link_mirror();
        changed=old!=local || peer!=remote;
    }
    if(changed || maintenance) {
        uint32_t left=k_hand(true),right=k_hand(false);
        memcpy(previous,&left,4);
        memcpy(previous+4,&right,4);
    }
    if(maintenance) metrics_tick(k_now(),link_connected(),obsolete);
    return changed;
}

// ChibiOS normally sleeps for 17 ms here. Keep the asynchronous transports
// serviced while QMK retains sole responsibility for wake detection.
void k_suspend_tick(void) {
    if (!running) return;
    link_finish_offer(false);
    gaming_suspend();
    link_step(k_now(), local, false);
    screen_suspend();
}

uint8_t matrix_scan(void) {
    if (!running) { local = boot_state(); return 1; }
    k_end();
    uint32_t old = local, peer = remote;
    uint32_t now = k_now();
    link_step(now, local, is_oled_on());
    if (k_primary()) deliver();
    else relay();
    metrics_tick(now, link_connected(), obsolete);
    return old != local || peer != remote;
}
bool input_idle(void) {
    return !(local|remote) && !near_ready && !far_ready && acquire(&keys.head)==keys.tail;
}
bool input_waiting(void) {
    return near_ready || far_ready || acquire(&keys.head)!=keys.tail;
}
