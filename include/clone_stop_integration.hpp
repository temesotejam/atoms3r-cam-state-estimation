#pragma once
#include "clone_stop_drain.hpp"
#include "clone_owner_transaction.hpp"
#include <utility>
namespace ase {
// One lifetime, one serialized owner. Bind the same guard/transaction for all
// steps. Only the worker uses workerDrain(), and never after quiescence.
// Stable guard and coordinator outlive every caller. No task deletion here.
// The caller must route ALL owner dispatch/poll and fault paths through this
// contract. No ISR calls, no reset/re-attach while quarantined.
template<class Guard,class Transaction>
class CloneStopIntegration {
    Guard& guard_;
    Transaction& tx_;
    CloneStopDrain drain_;
    enum : uint8_t { started=1, fault=2, timeout=4, senders=8,
                     ownerDone=16, osDone=32, detached=64 };
    uint8_t flags_=0; // owner-only
    bool has(uint8_t bit) const {return (flags_&bit)!=0;}
    bool stoppingHealthy() const {return has(started)&&!has(fault|detached);}
public:
    CloneStopIntegration(Guard& guard,Transaction& tx):guard_(guard),tx_(tx){}
    CloneStopIntegration(const CloneStopIntegration&)=delete;
    CloneStopIntegration& operator=(const CloneStopIntegration&)=delete;
    CloneStopDrain& workerDrain(){return drain_;}
    bool ownerMayDispatch() const {
        return flags_==0&&drain_.ownerMayDispatch()&&!tx_.visualStopped();
    }
    bool ownerFaulted() const {return has(fault);}
    bool ownerTimedOut() const {return has(timeout);}
    bool ownerDetached() const {return has(detached);}
    void ownerIntegrityFault(){if(!has(detached))flags_|=fault;}
    // Same serialized owner event; close admission before cancellation.
    // Even when a previous poll faulted, begin still closes the publisher.
    bool ownerBegin(CloneVisualNominal& m,CloneCovariance& p,unsigned& n,
                    CloneLifecycle& clock){
        if(has(started|detached))return false;
        flags_|=started;
        guard_.close();
        const bool visual=tx_.stopVisual(m,p,n,clock);
        const bool stop=drain_.ownerRequestStop();
        if(!visual||!stop)ownerIntegrityFault();
        return visual&&stop;
    }
    void ownerTimeout(){if(has(started)&&!has(detached))flags_|=timeout;}
    // A timeout is not a fault. A queue integrity failure or unexpected ACK
    // is conservatively sticky. Never poll through a retired owner endpoint.
    template<class... Args>
    OwnerVisualEvent ownerPoll(Args&&... args){
        using E=OwnerVisualEvent;
        if(has(ownerDone|detached))return E::none;
        if(has(fault))return E::fault;
        const E e=tx_.poll(std::forward<Args>(args)...);
        if(e==E::fault||e==E::unmatched)ownerIntegrityFault();
        return e;
    }
    bool ownerTryPermit(){
        return stoppingHealthy()&&!has(ownerDone)&&drain_.ownerTryPermit(tx_.mailbox);
    }
    // Independent external proof: all other notification sources CLOSED and
    // their final accesses complete, not merely a sampled idle indication.
    bool ownerConfirmSendersStopped(){
        if(!stoppingHealthy()||has(senders))return false;
        flags_|=senders;return true;
    }
    bool ownerCanFinishPipeline(){
        return stoppingHealthy()&&has(senders)&&!has(ownerDone)&&
               drain_.ownerWorkerQuiescent()&&guard_.publisherQuiescent();
    }
    // Call only AFTER owner's final pipeline access (including ACK polling).
    // IMU state/loop is not retired. No further tx/queue access afterward.
    bool ownerConfirmPipelineFinished(){
        if(!ownerCanFinishPipeline())return false;
        flags_|=ownerDone;return true;
    }
    // Independent OS retirement proof supplied by caller. A worker flag,
    // vTaskDelete request or timeout alone is NOT that proof.
    bool ownerConfirmOsRetired(){
        if(!stoppingHealthy()||!has(ownerDone)||has(osDone))return false;
        flags_|=osDone;return true;
    }
    // Only stable guard access remains. Returns endpoint to owner; does not
    // destroy endpoint, stack or task. One detach per coordinator lifetime.
    auto ownerDetach() -> decltype(guard_.detach()){
        if(!stoppingHealthy()||!has(ownerDone)||!has(osDone))return nullptr;
        auto endpoint=guard_.detach();
        if(!endpoint){ownerIntegrityFault();return nullptr;}
        flags_|=detached;return endpoint;
    }
};
} // namespace ase
