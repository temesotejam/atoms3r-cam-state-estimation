#pragma once
#include <cstdint>
namespace ase {
// A finite, phase-aligned 10 Hz workload. No catch-up bursts.
struct PoseCameraSlots {
    static constexpr uint64_t period=100000, count=50;
    uint32_t next=0, claimed=0;
    bool claim(uint64_t first,uint64_t now,uint32_t& slot){
        if(now<first)return false;
        const auto k=(now-first)/period;
        if(k>=count||k<next)return false;
        slot=static_cast<uint32_t>(k);next=slot+1;++claimed;return true;
    }
    uint32_t missed()const{return static_cast<uint32_t>(count)-claimed;}
    static bool onTime(uint64_t first,uint32_t slot,uint64_t now){
        return slot<count&&now>=first&&(now-first)/period==slot;
    }
};
}
