// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "scan/scan.h"
#include "metrics/event.h"
#include <string.h>

// Bit 31 is not a switch. It requests measurement only during detailed
// controller sessions. The old peer masks the flag out of its mirror.
#define WANT_ANCHOR (1u<<31)
_Static_assert(VALID_KEYS==0x3f7f7e7e,"timed wire holes");

// Encode a signed offset in the seven vacant switch bits and encoder byte.
// A clock sample newer than the request can still be in time for its reply.
static inline bool anchor_encode(uint8_t *out,uint32_t state,uint32_t peer_poll,uint32_t scan) {
    uint32_t delta=peer_poll-scan+4096u;
    if(delta>=32768 || (state&~VALID_KEYS)) return false;
    uint32_t packed=state|(delta&1)|((delta&6)<<6)|((delta&8)<<12)|
                    ((delta&16)<<19)|((delta&96)<<25);
    out[0]=delta>>7;
    memcpy(out+1,&packed,4);
    return true;
}

// Primary TX-end DMA and peer RX IRQ observe the same request boundary.
// Only elapsed times enter this estimate. Never compare absolute clocks.
static inline uint32_t anchor_decode(const uint8_t *in,uint32_t *state,uint32_t tx_end,uint32_t rx) {
    uint32_t word;
    memcpy(&word,in+1,4);
    *state=word&VALID_KEYS;
    uint32_t code=(in[0]<<7)|(word&1)|((word>>6)&6)|((word>>12)&8)|
                  ((word>>19)&16)|((word>>25)&96);
    uint32_t elapsed=rx-tx_end;
    uint32_t age=elapsed+code-4096u;
    return elapsed>3400 || age>32071 ? NO_TRANSIT : age;
}
