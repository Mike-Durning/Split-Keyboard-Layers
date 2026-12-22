// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/profile.h"
enum { PERIOD_US = 125, CAPACITY = 128, VALID_KEYS = 0x3f7f7e7e };
// ARMv6-M has no CTZ instruction. Keep this nonzero-mask lookup in
// the SRAM scanner without a libgcc flash call.
static inline __attribute__((always_inline)) unsigned first_edge(uint32_t mask) {
    unsigned bit=0;
    if(!(mask&0xffffu)){bit=16;mask>>=16;}
    if(!(mask&255u)){bit+=8;mask>>=8;}
    if(!(mask&15u)){bit+=4;mask>>=4;}
    if(!(mask&3u)){bit+=2;mask>>=2;}
    return bit+!(mask&1u);
}
typedef struct {
    uint32_t cooked, hold, waiting;
    uint32_t since[32], raw, raw_since[32];
    scan_policy_t policy;
} filter_t;
uint32_t qualify(filter_t *f, uint32_t raw, uint32_t now, bool slow);
typedef struct {
    transition_t slots[CAPACITY], latest;
    volatile uint32_t head, tail, revision;
    uint32_t sent, seen;
} channel_t;
bool post_transition(channel_t *q, uint32_t state, uint32_t when, uint32_t *depth);
bool next_transition(channel_t *q, transition_t *out, uint32_t *lost);
extern channel_t keys;

static inline uint32_t next_start(uint32_t deadline, uint32_t end, uint32_t *missed) {
    uint32_t next = deadline + PERIOD_US;
    if (due(end, next)) {
        uint32_t n = (end - next) / PERIOD_US + 1;
        *missed += n;
        next += n * PERIOD_US;
    }
    return next;
}
// D4 C6 D7 E6 and F6 F7 B1 B3. Read a single SIO sample for all seven inputs.
static inline uint8_t columns(uint32_t low, bool left) {
    if (!left) return ((low >> 23) & 1) | ((low >> 3) & 62) | ((low >> 15) & 64);
    return ((low >> 8) & 1) | ((low >> 26) & 2) | ((low >> 24) & 4) |
           ((low >> 19) & 8) | ((low >> 16) & 16) | ((low >> 18) & 32) | ((low >> 15) & 64);
}
void scan_run(bool left) __attribute__((noreturn));
bool scan_checkpoint(void);
void scan_enable(void);
uint32_t boot_state(void);
