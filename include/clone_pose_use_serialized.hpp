#pragma once
#include "clone_pose_use_transaction.hpp"
namespace ase {
// All producer mutations, owner replacement, policy replacement and mailbox
// accesses MUST use this SAME lock. References must outlive this adapter.
// Task context only, no nesting/reentry. Clock is a fast signed boot clock.
// Clock is sampled after acquisition; preparation and I/O remain outside.
template<class Snapshot,class Lock,class Clock,class Counter=uint64_t>
class PoseUseSerialized {
    using Slot=CloneThermalRetainedSlot<Snapshot>;
    using Policy=PoseUsePolicy<Counter>;
    using Tx=PoseUseTransaction<Snapshot,Counter>;
    class Guard {
        Lock& lock_;
    public:
        explicit Guard(Lock& lock):lock_(lock){lock_.lock();}
        ~Guard(){lock_.unlock();}
        Guard(const Guard&)=delete;
        Guard& operator=(const Guard&)=delete;
    };
    Lock& lock_;
    Clock& clock_;
    const Slot& slot_;
    const OwnerLifetimeHandle& owner_;
    const Policy& policy_;
    typename Tx::Mailbox& mailbox_;
public:
    PoseUseSerialized(Lock& lock,Clock& clock,const Slot& slot,
        const OwnerLifetimeHandle& owner,const Policy& policy,typename Tx::Mailbox& mailbox)
        :lock_(lock),clock_(clock),slot_(slot),owner_(owner),policy_(policy),mailbox_(mailbox){}
    PoseUseSerialized(const PoseUseSerialized&)=delete;
    PoseUseSerialized& operator=(const PoseUseSerialized&)=delete;
    bool capture(typename Tx::Capture& out){
        Guard guard(lock_);
        const int64_t now=clock_();
        return now>=0&&Tx::capture(slot_,owner_,policy_,uint64_t(now),out);
    }
    bool commit(const typename Tx::Prepared& prepared){
        Guard guard(lock_);
        const int64_t now=clock_();
        return now>=0&&Tx::commitMailbox(slot_,owner_,policy_,prepared,uint64_t(now),mailbox_);
    }
    bool consume(uint64_t effectUpperUs,PoseUseCommit& out){
        Guard guard(lock_);
        const int64_t now=clock_();
        return now>=0&&Tx::consumeMailbox(slot_,owner_,policy_,mailbox_,uint64_t(now),effectUpperUs,out);
    }
};
} // namespace ase
