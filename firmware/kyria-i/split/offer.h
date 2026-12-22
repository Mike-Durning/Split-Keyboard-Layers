// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/profile.h"
#include <string.h>

// Only the foreground master link owns an offer. A valid response to
// its exact OPTIONS ticket acknowledges the peer settings. Never publish
// the primary profile from a transport callback.
typedef struct {
    options_t settings;
    uint32_t deadline;
    uint16_t game;
    uint8_t mode;
    bool active, accepted;
} offer_t;

static inline bool offer_matches(const offer_t *offer,const options_t *settings,
                                 uint16_t game,uint8_t mode) {
    return offer->mode==mode && offer->game==game &&
           !memcmp(&offer->settings,settings,sizeof *settings);
}
static inline bool offer_expired(const offer_t *offer,uint32_t now) {
    return offer->active && due(now,offer->deadline);
}
