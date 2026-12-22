// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "board/contract.h"
typedef struct {uint32_t until; uint16_t content; bool valid,initialized;} screen_plan_t;
static inline bool changed(screen_plan_t *plan,uint16_t content) {
    if(plan->valid && plan->content==content) return false;
    plan->valid=true;
    plan->content=content;
    return true;
}
static inline bool service_due(screen_plan_t *plan,uint32_t now,bool wake,bool bus,bool dirty,bool busy) {
    if(bus || !plan->initialized) return true;
    bool scheduled=due(now,plan->until);
    if(busy && (!scheduled || now-plan->until<2000)) return false;
    return wake || dirty || scheduled;
}
