#pragma once
#include "clone_thermal_pose_snapshot.hpp"
#include "clone_thermal_retained_slot.hpp"
namespace ase {
using ThermalPoseSlot=CloneThermalRetainedSlot<ThermalPoseSnapshot>;
// Single serialized owner: history, anchor, residual and slot must describe
// the same estimator state. No replay under a cross-core spinlock.
// now is the logical completion time supplied by the owner; production must
// refresh/check actual completion time if the builder takes measurable time.
template<class Step>
RetainedPublish buildAndPublishRetainedThermalPose(ThermalPoseSlot& slot,
    const CloneThermalGyroHistory& history,PoseQualityTicket ticket,
    uint64_t anchorUs,Quat anchor,Vec3 residual,ThermalQuality anchorQuality,
    uint64_t now,uint64_t maxGap,uint64_t maxGyroAge,uint64_t maxThermalAge,Step step){
    return slot.buildAndPublish(ticket,now,[&](const CloneThermalQualityLatch& exact,ThermalPoseSnapshot& s){
        return buildThermalPoseSnapshot(history,exact,ticket,anchorUs,anchor,residual,
            anchorQuality,now,maxGap,maxGyroAge,maxThermalAge,step,s);
    });
}
// Clock-injected variant: clock() returns signed int64_t monotonic us.
// Retains the synchronous owner contract; no independent late-completion path.
template<class Clock,class Step>
RetainedPublish buildAndPublishTimedRetainedThermalPose(ThermalPoseSlot& slot,
    const CloneThermalGyroHistory& history,PoseQualityTicket ticket,
    uint64_t anchorUs,Quat anchor,Vec3 residual,ThermalQuality anchorQuality,
    uint64_t maxGap,uint64_t maxGyroAge,uint64_t maxThermalAge,Clock clock,Step step){
    return slot.buildAndPublishTimed(ticket,clock,[&](const CloneThermalQualityLatch& exact,
        uint64_t begin,ThermalPoseSnapshot& s){
        return buildThermalPoseSnapshot(history,exact,ticket,anchorUs,anchor,residual,
            anchorQuality,begin,maxGap,maxGyroAge,maxThermalAge,step,s);
    });
}
// A serialized convenience function, NOT an atomic actuator commitment.
// Retained authorization comes from the private slot, not the exact-current
// latch (which rejects the older sample after a normal advance).
// A prediction-budget failure leaves the retained unpredicted pose untouched.
inline bool predictRetainedThermalPose(const ThermalPoseSlot& slot,uint64_t now,
    PoseExtrapolationBudget budget,TaggedPosePrediction& out){
    ThermalPoseSnapshot s{};
    if(!slot.read(now,s))return false;
    PoseExtrapolation p{};
    if(!extrapolatePose(s.q,s.rate,s.ticket.sampleUs,s.ticket.sampleUs,now,3,budget,p))return false;
    out={s.ticket,p};return true;
}
} // namespace ase
