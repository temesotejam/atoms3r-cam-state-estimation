#pragma once
#include <atomic>
#include <cstdint>
namespace ase {
enum class PoseSlot : uint8_t { Late=1, Reject, Unknown, Stale, Fresh };
struct PoseWindowReport {
    bool timing=false, quality=false;
    uint32_t missing=0, late=0, timely=0, reject=0, unknown=0, stale=0, fresh=0;
    bool healthy() const { return timing && missing==0 && late==0; }
};
// Single writer; fixed run; no reset while any reader exists.
template<uint32_t Ticks, uint32_t Windows=50>
class PoseWindowSplit {
    static_assert(Ticks>=2 && Ticks<=127 && Windows>=1 && Windows<=2047,"finite run");
    std::atomic<uint32_t> t_{0}, q_{0};
    uint32_t next_=0, n_[5]={};
    static uint32_t pack(uint32_t w,uint32_t a,uint32_t b,uint32_t c=0) {
        return ((w+1)<<21)|(c<<14)|(b<<7)|a;
    }
    void clear() { for(auto &v:n_) v=0; }
public:
    bool record(uint32_t slot, PoseSlot state) {
        const uint32_t s=static_cast<uint32_t>(state);
        if(slot<next_ || slot>=Ticks*Windows || s<1 || s>5) return false;
        const uint32_t w=slot/Ticks;
        if(w!=next_/Ticks) clear();
        for(uint32_t i=0;i<s;++i) ++n_[i];
        next_=slot+1;
        if(next_%Ticks==0) {
            q_.store(pack(w,n_[2],n_[3],n_[4]),std::memory_order_relaxed);
            t_.store(pack(w,n_[0],n_[1]),std::memory_order_relaxed);
            clear();
        }
        return true;
    }
    static PoseWindowReport decode(uint32_t w,uint32_t t,uint32_t q) {
        PoseWindowReport r;
        if(w>=Windows || (t>>21)!=w+1 || ((t>>14)&127u)!=0) return r;
        const uint32_t a=t&127u,b=(t>>7)&127u;
        if(a>Ticks || b>a) return r;
        r.timing=true; r.missing=Ticks-a; r.late=a-b; r.timely=b;
        const uint32_t u=q&127u,k=(q>>7)&127u,f=(q>>14)&127u;
        if((q>>21)!=w+1 || u>b || k>u || f>k) return r;
        r.quality=true; r.reject=b-u; r.unknown=u-k; r.stale=k-f; r.fresh=f;
        return r;
    }
    PoseWindowReport read(uint32_t w) const {
        const uint32_t t=t_.load(std::memory_order_relaxed);
        const uint32_t q=q_.load(std::memory_order_relaxed);
        return decode(w,t,q);
    }
    bool lockFree() const { return t_.is_lock_free() && q_.is_lock_free(); }
};
}
