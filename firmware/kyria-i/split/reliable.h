// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "split/link.h"
#include "split/wire.h"

// Core 0 only. Retain the head until the primary has accepted it.
typedef struct {
    update_t q[64];
    uint32_t put, pop;
    uint8_t seq;
    bool in_flight;
} outbox_t;
uint32_t pending(const outbox_t *o);
bool enqueue(outbox_t *o, update_t u);
void confirm(outbox_t *o, uint8_t ack);
bool prepare_update(outbox_t *o, update_t *u, uint8_t *id);

typedef struct {
    transition_t next;
    uint8_t encoder, last;
    bool known, available;
} inbox_t;
bool accept_update(inbox_t *in, update_t u, uint8_t seq, bool change, uint32_t now);
void release_peer(inbox_t *in, uint32_t now);
bool get_update(inbox_t *in, transition_t *t, uint8_t *encoder);
void reply_query(frame_t *out, const frame_t *in);
void request_query(frame_t *out);
bool need_query(void);
void cancel_query(void);
void receive_query(const frame_t *in);
