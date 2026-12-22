// SPDX-License-Identifier: GPL-2.0-or-later
#include "split/reliable.h"
#include "metrics/metrics.h"

uint32_t pending(const outbox_t *o) { return o->put - o->pop; }
bool enqueue(outbox_t *o, update_t u) {
    if (pending(o) == 64) return false;
    o->q[o->put++ % 64] = u;
    maximum(&counters.v[LinkDepth], pending(o));
    return true;
}
void confirm(outbox_t *o, uint8_t ack) {
    if (o->in_flight && ack == o->seq) {
        o->pop++;
        o->in_flight = false;
    }
}
bool prepare_update(outbox_t *o, update_t *u, uint8_t *id) {
    if (!pending(o)) return false;
    if (o->in_flight) INC(Retries);
    else ++o->seq;
    o->in_flight = true;
    *id = o->seq;
    *u = o->q[o->pop % 64];
    INC(LinkTx);
    return true;
}

bool accept_update(inbox_t *in, update_t u, uint8_t seq, bool change, uint32_t now) {
    if (change && in->known) {
        if (in->last == seq) {
            INC(Replays);
            return true;
        }
        if ((uint8_t)(in->last + 1) != seq) return false;
    }
    if (in->available) return false;
    if (!change && u.state != in->next.state) INC(Repairs);
    if (change && !u.encoder && u.state == in->next.state) INC(Duplicates);
    in->available = u.encoder || u.state != in->next.state;
    in->next = (transition_t){u.state, now, seq};
    in->encoder = u.encoder;
    in->known = true;
    in->last = seq;
    return true;
}
void release_peer(inbox_t *in, uint32_t now) {
    if (in->available) INC(LinkLost);
    *in = (inbox_t){.available = true, .next = {.when = now}};
}
bool get_update(inbox_t *in, transition_t *t, uint8_t *encoder) {
    if (!in->available) return false;
    *t = in->next;
    *encoder = in->encoder;
    in->available = false;
    return true;
}
