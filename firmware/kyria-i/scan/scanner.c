// SPDX-License-Identifier: GPL-2.0-or-later
#include "scan/scan.h"
#include "metrics/metrics.h"
#include "hardware/gpio.h"
#include "hardware/structs/sio.h"

static volatile uint32_t boot, enabled;
static filter_t filter;
static uint32_t policy_version;
static uint32_t row[4];

void scan_enable(void) { publish(&enabled, 1); }
uint32_t boot_state(void) { return acquire(&boot); }

static void prepare(bool left) {
    // The two hands use the same eleven pads in different orders.
    const uint8_t pads[] = {4,5,6,7,8,20,21,22,23,26,27};
    const uint8_t right[] = {27,26,22,20};
    for (unsigned i = 0; i < sizeof pads; i++) {
        uint8_t pin = pads[i];
        sio_hw->gpio_oe_clr = 1u << pin;
        sio_hw->gpio_clr = 1u << pin;
        gpio_set_function(pin, GPIO_FUNC_SIO);
        gpio_pull_up(pin);
    }
    for (unsigned i = 0; i < 4; i++) row[i] = 1u << (left ? i + 4 : right[i]);
}

static RAM_FN uint32_t sample_rows(bool left, unsigned settle, bool early) {
    uint32_t raw = 0;
    for (unsigned i = 0; i < 4; i++) {
        sio_hw->gpio_oe_set = row[i]; // low while selected, pulled up after release
        uint32_t t = k_now();
        while (k_now() - t < 2) {}
        uint32_t low = ~sio_hw->gpio_in;
        sio_hw->gpio_oe_clr = row[i];
        t = k_now();
        raw |= (uint32_t)columns(low, left) << (8 * i);
        if (!early || i<3) while (k_now() - t < settle) {}
    }
    return raw & VALID_KEYS;
}

RAM_FN void scan_run(bool left) {
    prepare(left);
    // Only the startup snapshot is visible to Bootmagic. No input events
    // enter the normal stream until QMK finishes keyboard initialization.
    uint32_t candidate = 0, since = k_now();
    while (!acquire(&enabled)) {
        if (scan_checkpoint()) since = k_now();
        uint32_t raw = sample_rows(left, 30, false);
        if (candidate != raw) {
            candidate = raw;
            since = k_now();
            publish(&boot, 0);
        } else if (k_now() - since >= 5000) publish(&boot, candidate);
    }
    uint32_t deadline = k_now(), last = deadline;
    scan_window_t *w = scan_current();
    w->start = last;
    bool first = true, paused = false;
    for (;;) {
        if (scan_checkpoint()) {
            paused = true;
            filter.waiting = 0; filter.raw=filter.cooked; // a flash gap is not a stable electrical sample
            uint32_t resume = k_now();
            if (due(resume, deadline)) {
                w->skipped += (resume - deadline) / PERIOD_US + 1;
                deadline = resume;
            }
        }
        uint32_t now = k_now();
        if (!due(now, deadline)) continue;
        if (!first) {
            uint32_t gap = now - last;
            maximum(&w->max, gap);
            if (!paused) maximum(&w->ordinary, gap);
            else w->gaps++;
            if (gap >= BINS) w->sat++;
            else w->hist[gap]++;
            w->n++;
            if (now - w->start >= 1000000u) {
                w->span = now - w->start;
                scan_commit();
                w = scan_current();
                w->start = now;
            }
        }
        first = paused = false;
        last = now;
        uint8_t mode = mode_get();
        if(policy_read(&filter.policy,&policy_version)) {
            filter.hold=filter.waiting=0;
            filter.raw=filter.cooked;
        }
        unsigned settle = settling(mode);
        bool early = filter.policy.game != 0;
        uint32_t raw = sample_rows(left, settle, early);
        uint32_t detected = k_now();
        uint32_t old = filter.cooked;
        uint32_t state = qualify(&filter, raw, detected, mode & DEFER_PRESS);
        if (state != old && !post_transition(&keys, state, detected, &w->depth)) w->full++;
        if(state!=old && filter.policy.detail) {
            uint32_t changed=state^old;
            while(changed) {
                unsigned i=first_edge(changed);
                raw_sample(w,(state>>i)&1,detected-filter.raw_since[i]);
                changed &= changed-1;
            }
        }
        // Publish the complete gaming scan during the final row's release
        // interval. Never select the next row before the full interval.
        if (early) while (k_now()-detected < settle) {}
        uint32_t end = k_now();
        w->busy += end - now;
        maximum(&w->peak, end - now);
        deadline = next_start(deadline, end, &w->late);
    }
}
