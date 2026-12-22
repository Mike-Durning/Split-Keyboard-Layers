// SPDX-License-Identifier: GPL-2.0-or-later
#include "metrics/metrics.h"
#include "metrics/event.h"
#include "gaming/selection.h"
#include "gaming/controller.h"
#include "split/link.h"
#include "split/wire.h"
#include <string.h>

// da 4b 06 | op | id(lo hi) | page or options | nonce | 24 bytes
// op bits: 0 remote, 1 newest. Op 4 sets a whitelisted volatile profile.
// Status 0 unavailable, 0x40 pending, 0x80 valid plus left/primary bits.
void raw_hid_receive_kb(uint8_t *d, uint8_t n) {
    if (n != 32 || d[0] != 0xda || d[1] != 'K' || d[2] != 6 || d[3] > 5) {
        if (n) d[0] = 0xff;
        return;
    }
    uint8_t op = d[3], p = d[6];
    bool other = op & 1, newest = op & 2;
    uint16_t id = d[4] | (d[5] << 8);
    const uint16_t game=d[30] | (d[31]<<8);
    options_t profile;
    if (op==4) memcpy(&profile,d+8,sizeof profile);
    memset(d + 8, 0, 24);
    d[3] = 0;
    if (op == 5) {
        // Pages 0/1 are local evidence. Page 2 is the peer signature.
        other=p==2;
        if(p==4 && !id) {
            const uint32_t signature=CATALOG_SIGNATURE;
            const uint16_t current=game_active() ? controller_current()->id : 0;
            memcpy(d+8,&signature,4);
            memcpy(d+12,&current,2);
        } else if(p==3 && !id) link_snapshot(d+8);
        else if(other) {
            if(id || !link_connected()) return;
            query_t q={.page=CAPABILITY_PAGE,.id=CAPABILITY_ID};
            if(link_page(&q)!=READY) {d[3]=0x40;return;}
            if(q.page!=CAPABILITY_PAGE) return;
            memcpy(d+8,q.data,24);
        } else if((!p && !link_automatic()) || !event_read(p,id,d+8)) return;
    } else if (op == 4) {
        if(id!=0x4b43) return;
        enum selection_result result=selection_request(game,p,&profile);
        if(result==SELECT_PENDING) {d[3]=0x40;return;}
        if(result!=SELECT_APPLIED) return;
        uint32_t tag=options_tag();
        memcpy(d+8,&tag,sizeof tag);
    } else if (p >= PAGES) return;
    else if (other) {
        if (!link_connected()) return;
        query_t q = {.id = id, .page = p | (newest ? NEWEST : 0)};
        if (link_page(&q) != READY) { d[3] = 0x40; return; }
        if (q.page != p) return;
        id = q.id;
        memcpy(d + 8, q.data, 24);
    } else if (!history_page(&id, p, newest, d + 8)) return;
    d[3] = 0x80 | (other ? 0 : 2) | (other != k_left());
    memcpy(d + 4, &id, 2);
}
