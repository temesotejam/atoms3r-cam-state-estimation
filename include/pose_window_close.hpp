#pragma once
#include "pose_window_split.hpp"
namespace ase {
// Independent candidate. Exactly one writer; advance only after all earlier
// slots are completed or abandoned. No reset while readers exist. Counters
// are owner-only, or readable after externally synchronized retirement.
template<uint32_t Ticks, uint32_t Windows=50>
class PoseWindowClose {
    static_assert(Ticks>=2 && Ticks<=127 && Windows>=1 && Windows<=2047,"finite run");
    std::atomic<uint32_t> t_{0}, q_{0};
    uint32_t open_=0, next_=0, n_[5]={}, missing_=0, late_=0, publications_=0;
    static uint32_t pack(uint32_t w,uint32_t a,uint32_t b,uint32_t c=0) {
        return ((w+1)<<21)|(c<<14)|(b<<7)|a;
    }
    void publish(uint32_t w,bool empty) {
        q_.store(pack(w,empty?0:n_[2],empty?0:n_[3],empty?0:n_[4]),std::memory_order_relaxed);
        t_.store(pack(w,empty?0:n_[0],empty?0:n_[1]),std::memory_order_relaxed);
        ++publications_;
    }
public:
    bool advance(uint32_t target) {
        if(target<open_ || target>Windows) return false;
        if(target==open_) return true;
        const uint32_t span=target-open_;
        missing_+=span*Ticks-n_[0];
        late_+=n_[0]-n_[1];
        publish(target-1,span>1);
        open_=target; next_=open_*Ticks;
        for(auto &v:n_) v=0;
        return true;
    }
    bool record(uint32_t slot,PoseSlot state) {
        const uint32_t s=static_cast<uint32_t>(state);
        if(slot<next_ || slot>=Ticks*Windows || s<1 || s>5) return false;
        const uint32_t w=slot/Ticks;
        if(!advance(w)) return false;
        for(uint32_t i=0;i<s;++i) ++n_[i];
        next_=slot+1;
        if(next_%Ticks==0) return advance(w+1);
        return true;
    }
    PoseWindowReport read(uint32_t w) const {
        const uint32_t t=t_.load(std::memory_order_relaxed);
        const uint32_t q=q_.load(std::memory_order_relaxed);
        return PoseWindowSplit<Ticks,Windows>::decode(w,t,q);
    }
    uint32_t closed() const { return open_; }
    uint32_t missing() const { return missing_; }
    uint32_t late() const { return late_; }
    uint32_t publications() const { return publications_; }
    bool lockFree() const { return t_.is_lock_free() && q_.is_lock_free(); }
};
}
