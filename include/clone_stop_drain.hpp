#pragma once
#include <atomic>
#include <cstdint>
namespace ase {
// One lifetime only, no reset. Serialized owner; exactly one worker.
// Notifications are hints, not permission. Keep object alive until both
// endpoints and all notification senders are independently quiesced.
class CloneStopDrain {
public:
    enum class Phase : uint32_t { running, draining, permitted, quiescent };
    Phase phase() const {return phase_.load(std::memory_order_acquire);}
    // Owner only. All dispatch paths must check this in the same owner step.
    bool ownerMayDispatch() const {return phase()==Phase::running;}
    bool ownerRequestStop(){
        if(!ownerMayDispatch())return false;
        phase_.store(Phase::draining,std::memory_order_release);return true;
    }
    // Owner only; call after consuming the matching ACK, never after a fault
    // mistaken for idle. This does not establish publisher/task termination.
    template<class Box> bool ownerTryPermit(const Box& box){
        if(phase()!=Phase::draining||box.state()!=Box::State::idle)return false;
        phase_.store(Phase::permitted,std::memory_order_release);return true;
    }
    // Worker only, at a step boundary AFTER send/notify epilogue.
    template<class Pump> bool workerMayFinish(const Pump& pump) const {
        return phase()==Phase::permitted&&!pump.pending();
    }
    // Worker only, after workerMayFinish and ALL final shared accesses.
    // No further access to this object or shared pipeline after publication.
    template<class Pump> bool workerPublishQuiescent(const Pump& pump){
        if(!workerMayFinish(pump))return false;
        phase_.store(Phase::quiescent,std::memory_order_release);return true;
    }
    // Owner only. This is a memory handoff, NOT a join or TCB lifetime proof.
    bool ownerWorkerQuiescent() const {return phase()==Phase::quiescent;}
private:
    std::atomic<Phase> phase_{Phase::running};
};
} // namespace ase
