#pragma once
#include "clone_pose_use_budget.hpp"
#include "clone_thermal_owner_lifetime.hpp"
namespace ase {
template<class Counter> class PoseUsePolicy;
// Copy under owner serialization; budget can then be used outside the lock.
// Not a complete pose-use permit (owner, retained ticket and deadline separate).
class PosePolicySnapshot {
    OwnerLifetimeHandle revision_;
    PoseExtrapolationBudget budget_{};
    template<class> friend class PoseUsePolicy;
public:
    bool valid() const {return revision_.valid();}
    PoseExtrapolationBudget budget() const {return budget_;}
};
// One boot-wide counter shared with owner lifetimes and all policy instances.
// It must outlive EVERY outstanding snapshot, never reset or be reconstructed.
// All methods require external serialization. Invalid input leaves old policy;
// exhaustion on a valid update closes it. Every successful update (even an
// identical budget) gets a fresh identity; reconstructing the policy is safe
// only if the counter is retained. Separate boots/counters are not isolated.
template<class Counter=uint64_t> class PoseUsePolicy {
    OwnerLifetimeCounter<Counter>& counter_;
    PosePolicySnapshot current_{};
public:
    explicit PoseUsePolicy(OwnerLifetimeCounter<Counter>& counter):counter_(counter){}
    PoseUsePolicy(const PoseUsePolicy&)=delete;
    PoseUsePolicy& operator=(const PoseUsePolicy&)=delete;
    bool replace(PoseExtrapolationBudget b){
        if(!validPoseUseBudget(b))return false;
        auto next=counter_.issue();
        if(!next.valid()){close();return false;}
        current_.revision_=next;current_.budget_=b;return true;
    }
    void close(){current_=PosePolicySnapshot{};}
    PosePolicySnapshot capture() const {return current_;}
    bool isCurrent(const PosePolicySnapshot& s) const {
        return s.revision_.stamp(uint8_t{0}).matches(current_.revision_);
    }
};
} // namespace ase
