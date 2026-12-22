// SPDX-License-Identifier: GPL-2.0-or-later
#include "usb_match.h"
#include <cassert>
#include <cstdio>
int main() {
    using namespace timing;
    uint8_t b[172]={};
    b[8]=9;b[16]=2;b[72]=1;b[76]=9;
    Transfer event;
    assert(decode(b,sizeof b,300,event));
    assert(event.in && event.length==9 && event.device==9 && event.pipe==2);
    assert(!decode(b,75,123,event));
    std::vector<Transfer> e;
    for(int i=0;i<40;i++){
        e.push_back({9,3,i*2,32,false});e.push_back({9,4,i*2+1,32,true});
    }
    e.push_back({9,4,108,32,true});e.push_back({7,5,123,9,true});e.push_back({9,2,456,9,true});e.push_back(event);
    auto m=select(e,0,80);
    assert(m.candidates==1 && m.ticks.size()==2 && m.ticks[0]==300 && m.ticks[1]==456);
    e.push_back({9,2,200,32,true});assert(select(e,0,80).ticks.size()==3);
    e.push_back({9,1,234,9,true});assert(select(e,0,80).pipes==2);
    assert(!select(e,0,70).candidates);
    puts("USB metadata decode, non-target exclusion, ordering, ambiguous pipes and incomplete marker passed");
}
