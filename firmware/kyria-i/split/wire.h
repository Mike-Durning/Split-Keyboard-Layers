// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/contract.h"

enum { MAX_PACKET = 33, OPTIONS = 0, POLL = 1, SETTINGS, QUERY, EMPTY, CHANGE, SYNC, DATA,
       TIMED = 8, ACK_OK = 0x80, LEFT_HAND = 0x40, KIND = 0x3f, NEWEST = 0x80 };
typedef struct { uint8_t b[MAX_PACKET], n; } frame_t;
uint8_t wire_size(uint8_t kind);
void seal(frame_t *f, uint8_t op, uint8_t tag, uint8_t seq);
int parse_byte(frame_t *in, uint8_t b);

void line_init(void);
bool line_automatic(void);
void line_snapshot(uint8_t *dst);
uint32_t line_tx_end(void);
bool line_idle(void);
void line_speed(unsigned index);
void line_send(const frame_t *f);
bool line_read(uint8_t *value, uint32_t *arrival);
bool line_fault(void);
void line_abort(void);
