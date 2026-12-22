#pragma once
#include <stdint.h>
namespace ase {
// Monotonic common-clock microseconds; one owner, no catch-up jobs.
struct ProbeSchedule {
    static constexpr uint64_t periodUs=10000;
    uint64_t next;
    explicit ProbeSchedule(uint64_t first):next(first){}
    bool claim(uint64_t now,uint64_t& release,uint64_t& skipped){
        if(now<next)return false;
        skipped=(now-next)/periodUs;
        release=next+skipped*periodUs;
        next=release+periodUs;
        return true;
    }
};
// Unsigned wrap is intentional. Carry the checksum between chunks/jobs.
inline uint32_t probeChunk(uint32_t x){
    for(unsigned i=0;i<256;++i){x^=x<<13;x^=x>>17;x^=x<<5;}
    return x;
}
}
