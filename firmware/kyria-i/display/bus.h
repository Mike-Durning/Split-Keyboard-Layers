// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/contract.h"
enum bus_event { IDLE, BUSY, COMPLETE, FAULT, EXPIRED };
enum bus_event bus_step(uint32_t now);
bool bus_room(void);
bool bus_flush(void);
void bus_restart(void);
typedef struct { uint32_t deadline; bool waiting; } recovery_t;
static inline bool retry_display(recovery_t *r, uint32_t now, enum bus_event e) {
    if (e == FAULT || e == EXPIRED) {
        r->waiting = true;
        r->deadline = now + 250000;
    }
    if (!r->waiting || !due(now, r->deadline)) return false;
    r->waiting = false;
    return true;
}
