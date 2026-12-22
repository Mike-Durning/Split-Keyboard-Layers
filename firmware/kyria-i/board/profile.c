// SPDX-License-Identifier: GPL-2.0-or-later
#include "board/profile.h"
#include "metrics/metrics.h"
#include <string.h>
static options_t current;
static uint32_t revision, tag;
static volatile uint32_t generation;
static volatile uint32_t rules[17];
static bool policy_ok(uint8_t value) {
    unsigned ms=value&127;
    return ms>=1 && ms<=20;
}
bool options_valid(const options_t *p) {
    if(p->flags>31 || ((p->flags&REACTIVATE) && !(p->flags&CONTROLLER_PAD))) return false;
    if((p->flags&CONTROLLER_PAD) && ((p->flags&(DIRECT|ROLLOVER)) || p->ctrl)) return false;
    if((p->press || p->release) && (!policy_ok(p->press) || !policy_ok(p->release))) return false;
    if(p->flags&DIRECT) {
        if(p->negative<4 || p->negative>115 || p->positive<4 ||
           p->positive>115 || p->negative==p->positive) return false;
    } else if(p->negative || p->positive) return false;
    if(p->ctrl && !valid_position(p->ctrl)) return false;
    for(unsigned j=0;j<CUSTOM_KEYS;j++) {
        exception_t e=p->overrides[j];
        if(!e.position && !e.policy) continue;
        if(!valid_position(e.position) || !policy_ok(e.policy)) return false;
        for(unsigned i=0;i<j;i++) if(p->overrides[i].position==e.position) return false;
    }
    return true;
}
void options_apply(const options_t *p) {
    if(!memcmp(p,&current,sizeof current)) return;
    current=*p;
    revision++;
    INC(ConfigChanges);
    // The tag correlates configurations without exposing any mappings.
    tag=0;
    const uint8_t *bytes=(const uint8_t *)p;
    for(unsigned i=0;i<sizeof current;i++)
        tag=tag*16777619u ^ (i?bytes[i]:(bytes[i]&~REACTIVATE));
    tag=(tag<<1)|!!(p->flags&REACTIVATE);
    scan_policy_t policy={.detail=p->flags&DETAIL, .game=p->flags&CONTROLLER_PAD};
    memset(policy.down,p->press,32);
    memset(policy.up,p->release,32);
    for(unsigned i=0;i<CUSTOM_KEYS;i++){
        exception_t e=p->overrides[i];
        if(!e.position || ((e.position<=28)!=k_left())) continue;
        unsigned j=(e.position-1)%28;
        policy.down[j/7*8+j%7]=policy.up[j/7*8+j%7]=e.policy;
    }
    uint32_t data[17]={0};
    memcpy(data,&policy,sizeof policy);
    publish(&generation,revision*2-1);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    for(unsigned j=0;j<17;j++) __atomic_store_n(&rules[j],data[j],__ATOMIC_RELAXED);
    publish(&generation,revision*2);
}
bool game_active(void) { return (current.flags & CONTROLLER_PAD)!=0; }
const options_t *options_get(void){return &current;}
uint32_t options_epoch(void){return revision;}
uint32_t options_tag(void){return tag;}
RAM_FN bool policy_read(scan_policy_t *out,uint32_t *seen) {
    uint32_t g=acquire(&generation);
    if(g==*seen || (g&1)) return false;
    uint32_t data[17];
    for(unsigned j=0;j<17;j++) data[j]=__atomic_load_n(&rules[j],__ATOMIC_RELAXED);
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if(g!=acquire(&generation)) return false;
    *seen=g;
    volatile uint8_t *dst=(volatile uint8_t *)out;
    for(unsigned j=0;j<sizeof *out;j++) dst[j]=((const uint8_t *)data)[j];
    return true;
}
