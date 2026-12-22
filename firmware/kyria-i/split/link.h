// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/profile.h"
typedef struct { uint32_t state; uint8_t encoder; uint32_t when; } update_t;
typedef struct {
    uint8_t page;
    uint16_t id;
    uint8_t data[24];
} query_t;
enum { NO_ANSWER, NOT_READY, READY };
enum { CAPABILITY_PAGE=127, CAPABILITY_ID=0x4743 };

void link_init(void);
void link_step(uint32_t now, uint32_t local, bool lit);
bool link_connected(void);
bool link_automatic(void);
void link_snapshot(uint8_t *dst);
bool link_lit(void);
uint32_t link_mirror(void);
bool link_get(transition_t *remote, uint8_t *encoder,uint32_t *transit);
bool link_room(void);
void link_offer(uint32_t state, uint8_t encoder,uint32_t when);
bool link_pending(void);
int link_page(query_t *request);
int link_prepare_offer(const options_t *next,uint32_t signature,uint16_t game,uint8_t mode);
void link_finish_offer(bool commit);
// When the peer was absent on exit, consume holds in its next sync until release.
void link_quarantine_on_return(void);
