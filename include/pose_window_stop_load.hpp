#pragma once
#include "pose_window_close.hpp"
namespace ase {
// Single non-reentrant owner; monotonic stop; no reset. All callers must
// retire externally before destruction. Successful stop load is reservation
// point in SC order, not a guarantee of physical start before requestStop.
template<uint32_t Ticks, uint32_t Windows=50>
class PoseWindowStopLoad {
    PoseWindowClose<Ticks,Windows> ledger_;
    std::atomic<uint32_t> stop_{0}, ack_{0};
    uint32_t next_=0;
    bool busy_=false; // owner only
public:
    bool begin(uint32_t slot) {
        if(busy_ || slot<next_ || slot>=Ticks*Windows) return false;
        if(stop_.load()) return false;
        busy_=true; next_=slot+1; return true;
    }
    bool complete(PoseSlot s) {
        if(!busy_ || !ledger_.record(next_-1,s)) return false;
        busy_=false; return true;
    }
    bool abandon() {
        if(!busy_) return false;
        busy_=false; return true;
    }
    void requestStop() { stop_.store(1); }
    bool retire(uint32_t target) {
        if(busy_ || ack_.load(std::memory_order_relaxed) || !stop_.load() ||
           target>Windows || target*Ticks<next_) return false;
        if(!ledger_.advance(target)) return false;
        ack_.store(1,std::memory_order_release); return true;
    }
    bool acknowledged() const { return ack_.load(std::memory_order_acquire)!=0; }
    bool totals(uint32_t &closed,uint32_t &missing,uint32_t &late) const {
        if(!acknowledged()) return false;
        closed=ledger_.closed(); missing=ledger_.missing(); late=ledger_.late();
        return true;
    }
    template<class Clock>
    bool eligible(int64_t start,Clock clock) const {
        if(start<0 || stop_.load()) return false;
        const int64_t a=clock();
        if(a<start) return false;
        const int64_t w=(a-start)/100000;
        if(w<1 || w>=Windows) return false;
        const auto report=ledger_.read(static_cast<uint32_t>(w-1));
        const int64_t b=clock();
        return b>=a && (b-start)/100000==w && report.healthy() && !stop_.load();
    }
    bool lockFree() const { return stop_.is_lock_free() && ack_.is_lock_free() && ledger_.lockFree(); }
};
}
