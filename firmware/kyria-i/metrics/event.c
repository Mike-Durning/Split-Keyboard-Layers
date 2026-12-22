// SPDX-License-Identifier: GPL-2.0-or-later
#include "metrics/event.h"
#include "gaming/catalog.h"
#include <string.h>

// Foreground only. Never store the report, keys or absolute timestamps.
static game_event_t recent[EVENT_CAP];
static uint32_t serial, valid, invalid;
void event_append(game_event_t *e) {
    e->sequence=++serial;
    if(e->flags & EVENT_INVALID) invalid++;
    recent[(serial-1)%EVENT_CAP]=*e;
    if(valid<EVENT_CAP) valid++;
}
bool event_read(uint8_t page,uint16_t id,uint8_t *bytes) {
    if(!page && !id) {
        const uint32_t status[6]={CATALOG_SIGNATURE,serial,valid,invalid,EVENT_CAP,1};
        memcpy(bytes,status,24);
        return true;
    }
    if(page!=1) return false;
    uint16_t age=(uint16_t)(serial-id);
    if(age>=valid) return false;
    const game_event_t *e=&recent[(serial-age-1)%EVENT_CAP];
    if(e->sequence!=serial-age) return false;
    memcpy(bytes,e,24);
    return true;
}
