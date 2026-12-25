#pragma once
#include <cstdint>
namespace ase {
// Serialized fusion owner only. No shared memory or RTOS synchronization here.
// One immutable request in flight, including after expiry/reset. An ACK means
// the worker has ended ALL accesses for this request (bank writes and leases).
struct OwnerFrameKey { uint64_t epoch, seq, stamp; };
class CloneOwnerTransport {
public:
    enum class State : uint8_t { idle, pending, draining };
    enum class End : uint8_t { unmatched, bad_clock, timely, expired, drained };
    explicit CloneOwnerTransport(uint64_t maxAge=50000):maxAge_(maxAge){}
    // Owner must invalidate both clone metadata and the logical bank on reset.
    // A draining worker must ACK before reissue, even across epochs.
    bool reset(uint64_t epoch) {
        if(epoch<=epoch_)return false;
        epoch_=epoch;
        if(state_==State::pending)state_=State::draining;
        return true;
    }
    // Call only after a real gyro bracket exists; stamp is the exact logical
    // clone time. Caller must arrange clone creation and enqueue atomically
    // with respect to the serialized owner (not an RTOS critical section).
    bool begin(OwnerFrameKey k,uint64_t fusionTime,uint64_t wall,bool bracket) {
        if(!clock(wall))return false;
        if(state_!=State::idle||!epoch_||k.epoch!=epoch_||k.seq<=lastSeq_||
           !k.stamp||k.stamp!=fusionTime||!bracket||wall<k.stamp||
           wall-k.stamp>maxAge_)return false;
        active_=k;lastSeq_=k.seq;state_=State::pending;return true;
    }
    // Owner cancellation is not an ACK and does not alter the wall clock or epoch.
    // Keep the key until the matching worker completion has been consumed.
    void abandon(){if(state_==State::pending)state_=State::draining;}
    // True exactly once: caller must invalidate clones/logical bank BEFORE
    // handling another event. Does NOT permit reuse of the worker's bank.
    bool expire(uint64_t wall) {
        if(!clock(wall))return false;
        if(state_!=State::pending||wall-active_.stamp<=maxAge_)return false;
        state_=State::draining;return true;
    }
    // wall is owner receipt time, NOT the worker's finish timestamp. A timely
    // ACK is only transport eligibility; full CloneTicket, bankSeq, usability,
    // logical deadline and correction still belong to CloneLifecycle/owner.
    // expired requires invalidation; drained must never enter fusion. After
    // either, next bank operation MUST be seed (discard old bank first).
    End complete(OwnerFrameKey k,uint64_t wall) {
        if(!clock(wall))return End::bad_clock;
        if(state_==State::idle||!same(k,active_))return End::unmatched;
        const End e=state_==State::draining?End::drained:
            (wall-active_.stamp>maxAge_?End::expired:End::timely);
        active_={};state_=State::idle;return e;
    }
    State state() const {return state_;}
private:
    static bool same(OwnerFrameKey a,OwnerFrameKey b) {
        return a.epoch==b.epoch&&a.seq==b.seq&&a.stamp==b.stamp;
    }
    bool clock(uint64_t wall) {
        if(wall<lastWall_)return false;
        lastWall_=wall;return true;
    }
    uint64_t maxAge_,epoch_=0,lastSeq_=0,lastWall_=0;
    OwnerFrameKey active_{};
    State state_=State::idle;
};
} // namespace ase
