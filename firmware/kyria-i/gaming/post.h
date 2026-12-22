// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "gaming/layout.h"
#include <string.h>

// Thread context only. Reserve a complete slot under one ChibiOS lock.
// The normal queue notify callback starts hardware immediately if idle.
// Never flush another producer's partial packet or reset a full endpoint.
static RAM_FN bool game_post(usb_endpoint_in_t *endpoint,const pad_state_t *state) {
    output_buffers_queue_t *q=&endpoint->obqueue;
    bool posted=false;
    osalSysLock();
    if (usbGetDriverStateI(endpoint->config.usbp)==USB_ACTIVE &&
        !q->suspended && q->ptr==NULL && !obqIsFullI(q) &&
        obqGetEmptyBufferTimeoutS(q,TIME_IMMEDIATE)==MSG_OK) {
        q->ptr[0]=REPORT_ID_JOYSTICK;
        // The ID makes the payload unaligned. Eight explicit byte stores
        // keep the controller copy in SRAM while interrupts are masked.
        uint8_t *out=q->ptr;
        out[1]=state->x; out[2]=state->y; out[3]=state->r;
        out[4]=state->cx; out[5]=state->cy; out[6]=state->l;
        out[7]=state->buttons; out[8]=state->dpad;
        obqPostFullBufferS(q,1+sizeof *state);
        posted=true;
    }
    osalSysUnlock();
    return posted;
}
