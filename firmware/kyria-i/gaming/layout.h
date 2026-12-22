// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "gaming/axis.h"
#include "gaming/catalog.h"

// Slots 0..11 directly name joystick button bits. The remaining slots
// encode analog actions and modifiers, in profiles/resolve.py AXES order.
enum { X_NEG=12,X_POS,Y_NEG,Y_POS,CX_NEG,CX_POS,CY_NEG,CY_POS,
       MODIFY_X,MODIFY_Y,TRIGGER_L,TRIGGER_R,LIGHT,MID };
typedef struct {
    uint16_t id;
    char name[20];
    uint8_t binding[64], magnitudes[8], light, mid, defaults[22];
} controller_map_t;
extern const controller_map_t installed[GAME_COUNT];

typedef struct {
    int8_t x,y,r,cx,cy,l;
    uint8_t buttons,dpad;
} pad_state_t;
_Static_assert(sizeof(pad_state_t)==8,"six axes and twelve buttons");
typedef struct { uint32_t left,right,held; } controls_t;

// Each logical output has exactly one source. The resolver rejects aliases.
// Touch only changed switches. Unassigned switches never affect the snapshot.
static inline uint32_t toggle_controls(uint32_t delta,const uint8_t *slots) {
    uint32_t toggle=0;
    while(delta) {
        // Matching permutation in profiles/generate.py. An isolated bit
        // indexes one of 32 distinct entries without a flash CTZ helper.
        uint32_t single=delta & (0u-delta);
        unsigned output=slots[(single*0x077cb531u)>>27];
        if(output<32) toggle|=1u<<output;
        delta&=delta-1;
    }
    return toggle;
}
static inline uint32_t controls_update(controls_t *s,const controller_map_t *map,
                                       uint32_t left,uint32_t right) {
    if(s->left!=left) s->held^=toggle_controls(s->left^left,map->binding);
    if(s->right!=right) s->held^=toggle_controls(s->right^right,map->binding+32);
    s->left=left; s->right=right;
    return s->held;
}
static inline uint8_t horizontal(uint32_t held) { return (held>>X_NEG)&BOTH; }
static inline pad_state_t pad_map(const controller_map_t *map,uint32_t bits,uint8_t direction) {
    const uint8_t *size=map->magnitudes+2*((bits>>MODIFY_X)&3);
    #define HAS(k) ((int)((bits>>(k))&1u))
    const int l=HAS(TRIGGER_L), r=HAS(TRIGGER_R);
    pad_state_t result={
        .x=((direction==POS)-(direction==NEG))*size[0],
        .y=(HAS(Y_POS)-HAS(Y_NEG))*size[1],
        .r=r?127:HAS(MID)?map->mid:HAS(LIGHT)?map->light:0,
        .cx=(HAS(CX_POS)-HAS(CX_NEG))*127, .cy=(HAS(CY_POS)-HAS(CY_NEG))*127,
        .l=l*127, .buttons=(bits&255u)|(l<<5)|(r<<6), .dpad=(bits>>8)&15u
    };
    #undef HAS
    return result;
}
