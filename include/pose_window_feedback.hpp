#pragma once
#include <atomic>
#include <cstdint>

namespace ase {
// One writer per ledger, readers only use healthyFor(). One boot/run;
// all participants use the same zero-based scheduled slot/time origin.
// Missing final slot => no report, never a fabricated healthy window.
template<uint32_t Ticks, uint32_t Windows=50>
class PoseWindowFeedback {
    static_assert(Ticks>=2 && Windows>0 && Windows<=0x7fffffffu &&
                  Windows<=UINT32_MAX/Ticks,"bounded nonwrapping run");
    std::atomic<uint32_t> report_{0};
    uint32_t next_=0, good_=0;
public:
    // Call once AFTER the result is known, outside the pose lock.
    // onTime means valid result AND finish <= scheduled deadline.
    bool record(uint32_t slot,bool onTime) {
        if(slot<next_ || slot>=Ticks*Windows)return false;
        const uint32_t w=slot/Ticks;
        if(w!=next_/Ticks)good_=0;
        if(onTime)++good_;
        next_=slot+1;
        if(next_%Ticks==0){
            report_.store(((w+1u)<<1)|uint32_t(good_==Ticks),std::memory_order_relaxed);
            good_=0;
        }
        return true;
    }
    bool healthyFor(uint32_t w)const {
        if(w>=Windows)return false;
        return report_.load(std::memory_order_relaxed)==(((w+1u)<<1)|1u);
    }
    bool lockFree()const{return report_.is_lock_free();}
};
// Same-window immutable words; no other payload is synchronized.
// An overwritten/missing report fails closed, no retries or wake calls.
template<class Producer,class Consumer>
bool previousPoseWindowHealthy(const Producer& p,const Consumer& c,uint32_t current){
    return current!=0 && p.healthyFor(current-1) && c.healthyFor(current-1);
}
}
