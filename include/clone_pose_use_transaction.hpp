#pragma once
#include "clone_thermal_retained_slot.hpp"
#include "clone_pose_policy_revision.hpp"
namespace ase {
// Candidate: the supervisor supplies the CURRENT owner handle paired with
// the slot, in the same serialization domain as policy and logical output.
// Never call commit with a cached retired handle or a different slot.
// All times are from one monotonic boot clock. No RTOS or physical output here.
struct PoseUseCommit {
    PoseQualityTicket ticket;
    PoseExtrapolation prediction;
    uint64_t useUs, deadlineUs;
    float boundAtDeadline;
};
template<class Snapshot,class Counter=uint64_t>
class PoseUseTransaction {
    using Slot=CloneThermalRetainedSlot<Snapshot>;
    using Policy=PoseUsePolicy<Counter>;
    static bool sameOwner(OwnerLifetimeHandle a,OwnerLifetimeHandle b){
        return a.stamp(uint8_t{0}).matches(b);
    }
public:
    class Capture {
        friend class PoseUseTransaction<Snapshot,Counter>;
        OwnerLifetimeHandle owner_;
        PosePolicySnapshot policy_;
        Snapshot pose_{};
        uint64_t capturedUs_=0;
    public:
        Capture()=default;
    };
    class Prepared {
        friend class PoseUseTransaction<Snapshot,Counter>;
        OwnerLifetimeHandle owner_;
        PosePolicySnapshot policy_;
        PoseQualityTicket ticket_{};
        PoseExtrapolation prediction_{};
        uint64_t deadlineUs_=0;
        float bound_=0;
    public:
        Prepared()=default;
    };
    // Serialized. All rejection paths leave out unchanged; caller must
    // discard old output on false. Private fields bind sample/rate/budget.
    static bool capture(const Slot& slot,OwnerLifetimeHandle currentOwner,
        const Policy& policy,uint64_t now,Capture& out){
        if(!currentOwner.valid())return false;
        Capture c;
        c.policy_=policy.capture();
        if(!c.policy_.valid()||!slot.read(now,c.pose_))return false;
        c.owner_=currentOwner;c.capturedUs_=now;out=c;return true;
    }
    // Outside serialization. Prediction target is prepare time P.
    // U is an absolute deadline, not an unchecked P+slack addition.
    // Policy updates after capture require a fresh capture/prepare.
    static bool prepare(const Capture& c,uint64_t p,uint64_t u,Prepared& out){
        if(!c.owner_.valid()||!c.policy_.valid()||p<c.capturedUs_||u<p)return false;
        const auto& s=c.pose_;
        if(u<s.ticket.sampleUs||u<s.observedUs||
           u-s.ticket.sampleUs>s.maxGyroAgeUs||u-s.observedUs>s.maxThermalAgeUs)return false;
        const auto b=c.policy_.budget();
        Prepared v;
        if(!extrapolatePose(s.q,s.rate,s.ticket.sampleUs,s.ticket.sampleUs,p,3,b,v.prediction_))return false;
        if(!poseUseBound(v.prediction_,s.rate,s.ticket.sampleUs,u,b,b,v.bound_))return false;
        v.owner_=c.owner_;v.policy_=c.policy_;v.ticket_=s.ticket;v.deadlineUs_=u;
        out=v;return true;
    }
    // Serialized logical mailbox write. Sample now inside the serialization
    // domain, not before acquiring the lock. Integer checks only; no callback.
    // Repeated commit is allowed while current; exactly-once and downstream
    // mailbox retirement/physical effect freshness are separate contracts.
    static bool commit(const Slot& slot,OwnerLifetimeHandle currentOwner,
        const Policy& policy,const Prepared& v,uint64_t now,PoseUseCommit& mailbox){
        if(!sameOwner(v.owner_,currentOwner)||!policy.isCurrent(v.policy_)||
           now<v.prediction_.targetUs||now>v.deadlineUs_||
           !slot.matchesRetained(v.ticket_,now))return false;
        mailbox={v.ticket_,v.prediction_,now,v.deadlineUs_,v.bound_};
        return true;
    }
};
} // namespace ase
