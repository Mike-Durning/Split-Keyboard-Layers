// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "gaming/layout.h"

// One foreground owner. The USB adapter only reads a completed snapshot.
const controller_map_t *controller_current(void);
void controller_select(const controller_map_t *map);
bool controller_usb(const pad_state_t *state);
bool controller_leave(void);
void controller_suspend(void);
void controller_service(void);
bool controller_ready(void);
void controller_batch(uint32_t left,uint32_t right,bool priority);
bool controller_filter(uint8_t skip[8]);
