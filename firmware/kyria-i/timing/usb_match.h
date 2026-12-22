// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <algorithm>
#include <vector>
#include <map>
#include <cstring>

namespace timing {
struct Transfer { uint64_t device, pipe; int64_t stamp; uint32_t length; bool in; };
template<typename T> T field(const uint8_t *b, size_t at) {
    T value;
    memcpy(&value,b+at,sizeof(value));
    return value;
}
// UCX event 27 v0/v1. Decode the public fixed header fields only.
inline bool decode(const uint8_t *p, size_t size, int64_t stamp, Transfer& t) {
    if(size<80 || field<uint32_t>(p,44)!=0) return false;
    uint32_t n=field<uint32_t>(p,76);
    if(n!=32 && n!=9) return false;
    t={field<uint64_t>(p,8),field<uint64_t>(p,16),stamp,n,(field<uint32_t>(p,72)&1)!=0};
    return t.device && t.pipe && (n==32 || t.in);
}
struct Match {
    uint32_t candidates=0, pipes=0, sent=0, replies=0;
    std::vector<int64_t> ticks;
};
// A valid calibration has forty 32-byte OUTs and forty 32-byte INs on
// the same composite device, before any foreground measurement begins.
inline Match select(const std::vector<Transfer>& events,int64_t first,int64_t last) {
    struct Marker { uint32_t sent=0, replies=0; };
    std::map<uint64_t,Marker> devices;
    for(const auto& e:events) if(e.stamp>=first && e.stamp<=last && e.length==32) {
        auto& m=devices[e.device];
        if(e.in) m.replies++; else m.sent++;
    }
    Match result;
    uint64_t selected=0;
    for(const auto& item:devices) {
        const auto& m=item.second;
        if(m.sent==40 && m.replies==40) {
            selected=item.first;
            result.candidates++;
            result.sent=m.sent;
            result.replies=m.replies;
        }
    }
    if(result.candidates!=1) return result;
    std::map<uint64_t,bool> diagnostic;
    for(const auto& e:events)
        if(e.device==selected && e.stamp>=first && e.stamp<=last && e.length==32)
            diagnostic[e.pipe]=true;
    std::map<uint64_t,bool> pipes;
    for(const auto& e:events) if(e.device==selected && e.stamp>last && (e.length==9 || e.length==32) && e.in && !diagnostic.count(e.pipe)) {
        pipes[e.pipe]=true;
        result.ticks.push_back(e.stamp);
    }
    result.pipes=(uint32_t)pipes.size();
    std::sort(result.ticks.begin(),result.ticks.end());
    return result;
}
}
