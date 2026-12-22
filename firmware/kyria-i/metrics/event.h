// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/contract.h"
// All elapsed times refer to the primary clock from scan end or receipt,
// except transit (two durations around a common poll boundary).
typedef struct {
    uint32_t sequence, completion, transit;
    uint16_t take, prepare, post, launch, frames, flags;
} game_event_t;
_Static_assert(sizeof(game_event_t)==24,"one vendor payload");
enum { EVENT_REMOTE=4, EVENT_INVALID=8, EVENT_CAP=256 };
#define NO_TRANSIT UINT32_MAX
uint16_t game_frame_number(void);
void event_transit(uint32_t elapsed);
void event_append(game_event_t *event);
bool event_read(uint8_t page,uint16_t id,uint8_t *bytes);
