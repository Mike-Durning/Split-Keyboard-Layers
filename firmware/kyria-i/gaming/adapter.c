// SPDX-License-Identifier: GPL-2.0-or-later
#include QMK_KEYBOARD_H
#include "gaming/controller.h"
#include "metrics/metrics.h"

static axis_t axis;
static uint8_t owned[8][7],skip[8],counts[5];
static bool enabled,resuming,pad;
// Suspend runs in the foreground. Quarantine previously held bindings
// until release so a stale winner cannot be reactivated after resume.
void gaming_suspend(void) {
    if(options_get()->flags&CONTROLLER_PAD) { controller_suspend(); return; }
    if(!axis.held && !counts[CTRL])return;
    for(unsigned r=0;r<8;r++) for(unsigned c=0;c<7;c++)
        if(owned[r][c])owned[r][c]=3;
    counts[NEG]=counts[POS]=counts[CTRL]=0;
    axis=(axis_t){0};
    resuming=true;
}
void gaming_resume(void) {
    if(game_active() && k_primary()) {
        if(!controller_ready()) {
            k_end(); // a suspend wake scan must not be attributed to neutral
            controller_service();
        }
    }
    if(resuming) {
        resuming=false;
        send_keyboard_report();
    }
}
static uint8_t bind(const options_t *p,uint8_t row,uint8_t col) {
    if(p->ctrl==1+row*7+col) return CTRL;
    if(!(p->flags&DIRECT)) return 0;
    keypos_t pos={.row=row,.col=col};
    uint16_t code=keymap_key_to_keycode(layer_switch_get_layer(pos),pos);
    return code==p->negative ? NEG : code==p->positive ? POS : 0;
}
bool gaming_idle(void) {
    return !axis.held && !counts[CTRL] && !has_anykey() && !has_anymod();
}
bool gaming_nkro(void) {return !!(options_get()->flags&ROLLOVER);}
uint8_t gaming_mods(void) {return counts[CTRL]?1:0;}
bool gaming_skip(uint8_t row,uint8_t col) {return pad || (enabled && (skip[row]&(1u<<col)));}
void gaming_overlay(uint8_t *report,unsigned n,bool bits) {
    if(!axis.held) return;
    const options_t *p=options_get();
    axis_project(report,n,bits,p->negative,p->positive,axis.output);
}
// Called once per changed matrix batch, before the first ordinary QMK edge.
void gaming_batch(const uint8_t *last) {
    const options_t *p=options_get();
    pad=!!(p->flags&CONTROLLER_PAD);
    if(pad) { controller_batch(k_hand(true),k_hand(false),!!(p->flags&REACTIVATE)); return; }
    enabled=controller_filter(skip);
    if(enabled) return; // Held exits are permitted only into plain typing.
    enabled=(p->flags&DIRECT) || p->ctrl;
    if(!enabled) return;
    uint32_t start=trace_start();
    uint8_t old=axis.output,previous=axis.held,ctrl=counts[CTRL];
    for(uint8_t r=0;r<8;r++) {
        uint8_t row=matrix_get_row(r), delta=row^last[r];
        skip[r]=0;
        while(delta) {
            unsigned c=__builtin_ctz(delta);
            delta &= delta-1;
            if(c>=7) continue;
            uint8_t *source=&owned[r][c];
            if(row & (1u<<c)) {
                if(!*source) *source=bind(p,r,c);
                if(!*source) continue;
                counts[*source]++;
            } else {
                if(!*source) continue;
                if(*source!=3) counts[*source]--;
                *source=0;
            }
            skip[r]|=1u<<c;
        }
    }
    uint8_t held=(counts[NEG]?NEG:0)|(counts[POS]?POS:0);
    uint8_t output=axis_next(&axis,held,false);
    if(!previous && held==BOTH) INC(TieBatches);
    if(output!=old) {
        INC(DirectionChanges);
        if((old==NEG && output==POS)||(old==POS && output==NEG)) INC(Reversals);
    }
    trace_finish(DirectionWork,start);
    if(output!=old || ctrl!=counts[CTRL]) send_keyboard_report();
}
