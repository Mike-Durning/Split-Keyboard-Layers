// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/contract.h"

// Private to the GP1 PIO adapter. Once per frame, PIO flag 4 requests
// turnaround. The hardware returns RX permission on 6 and notifies Core 0
// on 1 only after the weak receive bias and timer capture are committed.
bool turn_init(unsigned pin);
void turn_cancel(void);
bool turn_recover(void);
void turn_arm(void);
uint32_t turn_boundary(void);
