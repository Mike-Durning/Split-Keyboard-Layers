// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/contract.h"
enum { DETAIL=1, DIRECT=2, REACTIVATE=4, ROLLOVER=8, CONTROLLER_PAD=16, DEFERRED=128, CUSTOM_KEYS=8 };
typedef struct { uint8_t position, policy; } exception_t;
typedef struct {
    uint8_t flags, press, release, negative, positive, ctrl;
    exception_t overrides[CUSTOM_KEYS];
} options_t;
_Static_assert(sizeof(options_t)==22,"session wire size");
bool options_valid(const options_t *p);
void options_apply(const options_t *p);
const options_t *options_get(void); // foreground readers only
uint32_t options_epoch(void);
uint32_t options_tag(void);
bool input_idle(void);
static inline bool detail_on(void) {return (options_get()->flags & DETAIL)!=0;}
static inline bool valid_position(unsigned n) {
    if (!n || n>56) return false;
    unsigned i=(n-1)%28;
    return (0x3f7f7e7eu >> (i/7*8+i%7))&1;
}
// Per-side policy snapshot, published to Core 1 without waiting for a writer.
typedef struct { uint8_t down[32], up[32], detail, game; } scan_policy_t;
bool policy_read(scan_policy_t *out, uint32_t *seen);
