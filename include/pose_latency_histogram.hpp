#pragma once
#include <cstdint>
#include <limits>
namespace ase {
// Diagnostic, single writer only. Inclusive upper edges in microseconds;
// bin 15 is unbounded. Read only after writer stops or on the same task.
struct PoseLatencyHistogram {
    uint32_t bins[16]={};
    static unsigned index(uint64_t us){
        static constexpr uint32_t edges[15]={0,1,2,4,8,16,32,64,128,256,512,1000,2000,5000,10000};
        unsigned lo=0,hi=15;
        while(lo<hi){
            const unsigned mid=lo+(hi-lo)/2;
            if(us<=edges[mid])hi=mid;else lo=mid+1;
        }
        return lo;
    }
    bool record(uint64_t us){
        auto& n=bins[index(us)];
        if(n==std::numeric_limits<uint32_t>::max())return false;
        ++n;return true;
    }
    uint64_t count()const{
        uint64_t n=0;for(auto x:bins)n+=x;return n;
    }
};
static_assert(sizeof(PoseLatencyHistogram)==64,"fixed diagnostic RAM");
}
