#pragma once
#include "pose_window_close.hpp"
namespace ase {
// Finite run, one owner, any stop requester/readers. No reset or destruction
// until all callers have retired externally. Stop is monotonic, not a lease.
template<uint32_t Ticks, uint32_t Windows=50>
class PoseWindowRetire {
    enum : uint32_t { Busy=1, Stop=2, Ack=4 };
    PoseWindowClose<Ticks,Windows> ledger_;
    std::atomic<uint32_t> state_{0};
    uint32_t next_=0; // owner only, also reserves abandoned slots
public:
    bool begin(uint32_t slot) {
        if(slot<next_ || slot>=Ticks*Windows) return false;
        uint32_t expected=0;
        if(!state_.compare_exchange_strong(expected,Busy)) return false;
        next_=slot+1;
        return true;
    }
    bool complete(PoseSlot s) {
        if(!(state_.load()&Busy)) return false;
        if(!ledger_.record(next_-1,s)) return false;
        state_.fetch_and(~uint32_t(Busy));
        return true;
    }
    bool abandon() {
        if(!(state_.load()&Busy)) return false;
        state_.fetch_and(~uint32_t(Busy));
        return true;
    }
    void requestStop() { state_.fetch_or(Stop); }
    // Owner supplies elapsed complete-window horizon; do not count future
    // windows. If a reserved slot lies in a partial window, defer retirement
    // until its end, or choose a different explicit accounting contract.
    bool retire(uint32_t target) {
        if(state_.load()!=Stop || target>Windows || target*Ticks<next_) return false;
        if(!ledger_.advance(target)) return false;
        state_.store(Stop|Ack,std::memory_order_release);
        return true;
    }
    bool acknowledged() const { return (state_.load(std::memory_order_acquire)&Ack)!=0; }
    // Owner counters may only be read by another task after ACK. No later writes.
    bool totals(uint32_t &closed,uint32_t &missing,uint32_t &late) const {
        if(!acknowledged()) return false;
        closed=ledger_.closed(); missing=ledger_.missing(); late=ledger_.late();
        return true;
    }
    template<class Clock>
    bool eligible(int64_t start,Clock clock) const {
        if(start<0 || (state_.load()&Stop)) return false;
        const int64_t a=clock();
        if(a<start) return false;
        const int64_t w=(a-start)/100000;
        if(w<1 || w>=Windows) return false;
        const auto report=ledger_.read(static_cast<uint32_t>(w-1));
        const int64_t b=clock();
        return b>=a && (b-start)/100000==w && report.healthy() && !(state_.load()&Stop);
    }
    bool lockFree() const { return state_.is_lock_free() && ledger_.lockFree(); }
};
}
