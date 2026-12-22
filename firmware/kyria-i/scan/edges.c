// SPDX-License-Identifier: GPL-2.0-or-later
#include "scan/scan.h"

channel_t keys;

// Edge policy uses the accepted edge's lockout. Deferred edges instead
// require continuous stability. Zero selects C's existing rules.
RAM_FN uint32_t qualify(filter_t *f, uint32_t raw, uint32_t now, bool slow) {
    uint32_t changed = f->raw ^ raw;
    f->raw = raw;
    uint32_t pending = changed | (raw ^ f->cooked) | f->hold | f->waiting;
    while (pending) {
        unsigned i=first_edge(pending);
        uint32_t bit=1u<<i;
        pending &= pending-1;
        if(changed & bit) f->raw_since[i]=now;
        if(f->hold&bit) {
            unsigned last=(f->cooked&bit)?f->policy.down[i]:f->policy.up[i];
            if(now-f->since[i] < (last?(last&127):5)*1000u) continue;
            f->hold &= ~bit;
        }
        if(!((raw^f->cooked)&bit)) {f->waiting &= ~bit; continue;}
        uint8_t edge=(raw&bit)?f->policy.down[i]:f->policy.up[i];
        if(!edge) edge=(raw&bit)&&!slow?5:DEFERRED|5;
        if(!(edge&DEFERRED)) {
            f->since[i]=now;
            f->hold |= bit;
            f->waiting &= ~bit;
            f->cooked ^= bit;
        } else if(!(f->waiting&bit)) {
            f->waiting |= bit;
            f->since[i]=now;
        } else if(now-f->since[i] >= (edge&127)*1000u) {
            f->waiting &= ~bit;
            f->cooked ^= bit;
        }
    }
    return f->cooked;
}

// All edges accepted by one scan form one ordered entry. A full queue never
// overwrites an unread entry. The seqlock also publishes a repair snapshot.
RAM_FN bool post_transition(channel_t *q, uint32_t state, uint32_t when, uint32_t *depth) {
    uint32_t rev = q->revision, head = q->head;
    publish(&q->revision, rev + 1);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    transition_t t = {state, when, ++q->sent};
    __atomic_store_n(&q->latest.state, state, __ATOMIC_RELAXED);
    __atomic_store_n(&q->latest.when, when, __ATOMIC_RELAXED);
    __atomic_store_n(&q->latest.seq, t.seq, __ATOMIC_RELAXED);
    uint32_t n = head - acquire(&q->tail);
    if (n < CAPACITY) {
        q->slots[head % CAPACITY] = t;
        publish(&q->head, head + 1);
        if (*depth < n + 1) *depth = n + 1;
    }
    publish(&q->revision, rev + 2);
    return n < CAPACITY;
}

bool next_transition(channel_t *q, transition_t *out, uint32_t *lost) {
    uint32_t tail = q->tail;
    if (tail != acquire(&q->head)) {
        *out = q->slots[tail % CAPACITY];
        publish(&q->tail, tail + 1);
    } else {
        uint32_t rev = acquire(&q->revision);
        if ((rev & 1) || acquire(&q->head) != tail) return false;
        transition_t copy = {
            __atomic_load_n(&q->latest.state, __ATOMIC_RELAXED),
            __atomic_load_n(&q->latest.when, __ATOMIC_RELAXED),
            __atomic_load_n(&q->latest.seq, __ATOMIC_RELAXED)
        };
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (rev != acquire(&q->revision) || copy.seq == q->seen) return false;
        *out = copy;
    }
    uint32_t gap = out->seq - q->seen - 1;
    *lost += gap;
    q->seen = out->seq;
    return true;
}
