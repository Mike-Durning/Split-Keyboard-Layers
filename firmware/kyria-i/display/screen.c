// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "display/bus.h"
#include "gaming/controller.h"
#include "metrics/metrics.h"
#include "split/link.h"

static recovery_t recovery;
static uint8_t previous;
static bool wake;
#include "display/plan.h"
extern OLED_BLOCK_TYPE oled_dirty;
static screen_plan_t schedule;
static bool refresh;
static const controller_map_t *label;
static const controller_map_t *display_game(void) {
    return k_primary() && game_active() && !(mode_get()&SCREEN_MASK) ? controller_current() : NULL;
}
static uint32_t next_stats;

bool oled_task_user(void) {
    if ((mode_get() & SCREEN_MASK) != SCREEN_STATS) {
        if(label) {
            if(changed(&schedule,label->id)) {
                oled_write_ln("Gaming Controller",false);
                oled_write_ln(label->name,false);
            }
            return false;
        }
        uint16_t state=k_primary()?
            (uint16_t)(get_highest_layer(layer_state|default_layer_state)<<8) | host_keyboard_led_state().raw:
            0xffff;
        return changed(&schedule,state);
    }
    if(schedule.valid && !due(k_now(),next_stats)) return false;
    next_stats=k_now()+1000000;
    schedule.valid=true;
    uint32_t hz, peak, misses;
    metrics_display(&hz, &peak, &misses);
    oled_write_ln(k_primary() ? "Kyria D   USB" : "Kyria D   Remote", false);
    oled_write(k_left() ? "Left    " : "Right   ", false);
    oled_write_ln(link_connected() ? "Linked" : "Solo  ", false);
    oled_write("Scan/s   ", false);
    oled_write_ln(get_u16_str(MIN(hz, 65535u), ' '), false);
    oled_write("Max us   ", false);
    oled_write_ln(get_u16_str(MIN(peak, 65535u), ' '), false);
    oled_write("Missed   ", false);
    oled_write_ln(get_u16_str(MIN(misses, 65535u), ' '), false);
    return false;
}

static void update(uint32_t now, bool suspended) {
    enum bus_event e = recovery.waiting ? IDLE : bus_step(now);
    if (e == COMPLETE) INC(Transfers);
    if (e == EXPIRED) INC(OledTimeouts);
    if (e == FAULT) INC(OledErrors);
    if (retry_display(&recovery, now, e)) {
        INC(OledRetries);
        schedule.valid=false;
        oled_init(OLED_ROTATION_0);
        wake = true;
        return;
    }
    if (recovery.waiting || !bus_room()) return;
    if (suspended) {
        if (is_oled_on()) oled_off();
        return;
    }
    uint8_t mode = mode_get() & SCREEN_MASK;
    const controller_map_t *target=display_game();
    if (mode != previous || target!=label) {
        label=target;
        schedule.valid=false;
        oled_clear();
        wake = true;
        previous = mode;
    }
    if (mode == SCREEN_OFF || (!k_primary() && !link_lit())) {
        if (is_oled_on()) oled_off();
        return;
    }
    if (wake || (!k_primary() && link_connected() && link_lit())) oled_on();
    wake = false;
    if(refresh || oled_dirty) oled_task();
}
void screen_service(bool activity) {
    uint32_t start=k_now();
    wake |= activity;
    uint8_t mode=mode_get()&SCREEN_MASK;
    bool switched=display_game()!=label;
    bool foreign=!k_primary() && link_connected();
    bool lit=mode!=SCREEN_OFF && (!foreign || link_lit());
    bool power=foreign && lit!=is_oled_on();
    if(recovery.waiting && !due(start,recovery.deadline)) return;
    bool bus=!bus_flush() || recovery.waiting;
    if(!service_due(&schedule,start,(wake && lit)||power||switched||mode!=previous,bus,lit && oled_dirty,input_waiting()))return;
    refresh=switched || !schedule.initialized || due(start,schedule.until) || previous!=mode;
    if(refresh) {
        schedule.initialized=true;
        schedule.until=start+50000;
    }
    update(start,false);
    if(!lit) wake=false;
    measure(OledCalls,k_now()-start);
}
void screen_suspend(void) {
    schedule.initialized=false;
    update(k_now(),true);
}
