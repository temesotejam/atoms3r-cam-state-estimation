#pragma once
#include "pose_latency_histogram.hpp"
namespace ase {
// Producer sample timestamp and successful-publication serial are copied
// together with the authorization clock under the existing shared lock.
struct PoseProbeStamp {
    uint64_t now, sample, serial;
};
struct PoseProbePhase {
    PoseLatencyHistogram age, interval;
    uint32_t attempts[6]={}, advanced[6]={}, rejected[6]={};
    uint32_t advancedAccepted=0, invalid=0;
    static bool valid(const PoseProbeStamp& s){return s.serial!=0&&s.now>=s.sample;}
    static unsigned band(uint64_t ageUs){
        return ageUs>=2500?5u:static_cast<unsigned>(ageUs/500);
    }
    bool capture(const PoseProbeStamp& s){
        if(!valid(s)){++invalid;return false;}
        return age.record(s.now-s.sample);
    }
    bool commit(const PoseProbeStamp& c,const PoseProbeStamp& m,bool ok){
        if(!valid(c)||!valid(m)||m.now<c.now||m.serial<c.serial||
           (m.serial==c.serial&&m.sample!=c.sample)||
           (m.serial>c.serial&&m.sample<c.sample)){++invalid;return false;}
        const auto b=band(c.now-c.sample);
        if(!interval.record(m.now-c.now)){++invalid;return false;}
        ++attempts[b];
        if(!ok)++rejected[b];
        if(m.serial!=c.serial){++advanced[b];if(ok)++advancedAccepted;}
        return true;
    }
    static uint64_t sum(const uint32_t (&a)[6]){
        uint64_t total=0;for(auto n:a)total+=n;return total;
    }
};
static_assert(sizeof(PoseProbePhase)==208,"bounded phase diagnostic");
}
