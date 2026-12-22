// SPDX-License-Identifier: GPL-2.0-or-later
#include "gaming/selection.h"
#include "gaming/controller.h"
#include "split/link.h"
#include <string.h>

static const controller_map_t *find_game(uint16_t id) {
    if(!id) return &installed[0]; // explicit diagnostic options
    for(unsigned i=0;i<GAME_COUNT;i++) if(installed[i].id==id) return &installed[i];
    return NULL;
}

static enum selection_result reject(void) {
    link_finish_offer(false);
    return SELECT_REJECTED;
}

enum selection_result selection_request(uint16_t game,uint8_t mode,const options_t *profile) {
    if(!k_primary() || !valid_mode(mode) || !options_valid(profile)) return reject();
    const bool pad=(profile->flags & CONTROLLER_PAD)!=0;
    const controller_map_t *target=pad?find_game(game):NULL;
    if(pad && !target) return reject();
    if(game) {
        if(!target) return reject();
        options_t expected;
        memcpy(&expected,target->defaults,sizeof expected);
        expected.flags|=profile->flags & DETAIL;
        if(memcmp(profile,&expected,sizeof expected)) return reject();
    }
    const options_t typing={0};
    const bool escape=game_active() && !pad && mode==KYRIA_DEFAULT_MODE &&
                      !memcmp(profile,&typing,sizeof typing);
    if(input_waiting() || link_pending()) return reject();
    if(!escape && (!input_idle() || !gaming_idle())) return reject();
    if(pad) {
        int result=link_prepare_offer(profile,CATALOG_SIGNATURE,game,mode);
        if(result==NOT_READY) return SELECT_PENDING;
        if(result!=READY) return reject();
    }
    // A held keyboard cannot enter. A held controller can escape even
    // without the peer. Do not discard pending reports on a failed exit.
    if(game_active() && (!pad || controller_current()!=target) && !controller_leave())
        return reject();
    if(game_active() && !pad) link_quarantine_on_return();
    if(pad) controller_select(target);
    options_apply(profile);
    mode_apply(mode);
    link_finish_offer(pad);
    return SELECT_APPLIED;
}
