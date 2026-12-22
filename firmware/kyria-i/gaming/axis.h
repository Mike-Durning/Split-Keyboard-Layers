// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
enum { NEG=1, POS=2, BOTH=3, CTRL=4 };
typedef struct {uint8_t held, output;} axis_t;
// Logical edges, so lifting one of two bindings for the same direction
// does not release that direction. Simultaneous new opposites tie neutral.
static inline uint8_t axis_next(axis_t *a,uint8_t held,bool priority) {
    uint8_t pressed=held & ~a->held;
    a->held=held;
    if(!priority || held!=BOTH) a->output=held;
    else if(pressed) a->output=pressed==BOTH?0:pressed;
    return a->output;
}
// Apply to a transient copy only. Reserve other keys' slots even at 6KRO.
static inline void axis_project(uint8_t *buf,unsigned n,bool bits,
                                uint8_t neg,uint8_t pos,uint8_t output) {
    if(bits) {
        if(neg/8<n) buf[neg/8]=(buf[neg/8]&~(1u<<(neg%8))) | (!!(output&NEG)<<(neg%8));
        if(pos/8<n) buf[pos/8]=(buf[pos/8]&~(1u<<(pos%8))) | (!!(output&POS)<<(pos%8));
        return;
    }
    for(unsigned i=0;i<n;i++) if(buf[i]==neg || buf[i]==pos) buf[i]=0;
    for(unsigned i=0;i<n && output;i++) if(!buf[i]) {
        uint8_t add=output&NEG?NEG:POS;
        buf[i]=add==NEG?neg:pos;
        output &= ~add;
    }
}
