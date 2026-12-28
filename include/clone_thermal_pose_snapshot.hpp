#pragma once
#include "clone_thermal_live_output.hpp"
#include "clone_thermal_quality_latch.hpp"
#include "clone_pose_extrapolation.hpp"
namespace ase {
// Copy by value; treat as immutable after build. Single serialized owner only.
// This is the exact-current-ticket candidate, not the retained/coalesced API.
struct ThermalPoseSnapshot {
    PoseQualityTicket ticket;
    Quat q;
    Vec3 rate;
    uint64_t observedUs, builtUs, maxGyroAgeUs, maxThermalAgeUs;
};
struct TaggedPosePrediction { PoseQualityTicket ticket; PoseExtrapolation value; };
inline bool samePoseTicket(PoseQualityTicket a, PoseQualityTicket b){
    return a.epoch==b.epoch&&a.revision==b.revision&&a.generation==b.generation&&a.sampleUs==b.sampleUs;
}
// Caller owns anchor, residual, and history, with provenance matching ticket.
// Use the SAME residual for nominal replay and endpoint correction. Build does
// not publish or change latch; owner must publish the actual nominal result.
// Prediction failure alone is not evidence that the unpredicted pose is invalid.
// On rejection out is unchanged and must not be treated as a newly built value.
template<class Step>
bool buildThermalPoseSnapshot(const CloneThermalGyroHistory& history,
    const CloneThermalQualityLatch& latch, PoseQualityTicket ticket,
    uint64_t anchorUs, Quat anchor, Vec3 residual, ThermalQuality anchorQuality,
    uint64_t now, uint64_t maxGap, uint64_t maxGyroAge, uint64_t maxThermalAge,
    Step step, ThermalPoseSnapshot& out){
    if(!samePoseTicket(ticket,latch.ticket())||!ticket.generation||
       static_cast<unsigned>(anchorQuality)>1)return false;
    const auto live=makeCloneThermalLiveOutput(history,ticket.epoch,anchorUs,anchor,residual,
        ticket.revision,now,maxGap,maxGyroAge,maxThermalAge,anchorQuality,true,step);
    if(!live.valid()||live.sampleUs!=ticket.sampleUs||static_cast<unsigned>(live.quality)>1)return false;
    const float bias[3]={residual.x,residual.y,residual.z};
    ThermalEndpointRate endpoint{};
    if(history.endpointRate(ticket.epoch,ticket.sampleUs,now,maxThermalAge,bias,endpoint)
       !=ThermalHistoryStatus::ok)return false;
    const float n=live.q.w*live.q.w+live.q.x*live.q.x+live.q.y*live.q.y+live.q.z*live.q.z;
    if(!(n>=.99f&&n<=1.01f))return false;
    out={ticket,live.q,{endpoint.rate[0],endpoint.rate[1],endpoint.rate[2]},
        endpoint.observedUs,now,maxGyroAge,maxThermalAge};
    return true;
}
// Revalidate at target/read time: a fresh capture may have expired in the queue.
// Does not revoke copies or make an actuator write atomic with invalidation.
inline bool thermalPoseSnapshotCurrent(const CloneThermalQualityLatch& latch,
    const ThermalPoseSnapshot& s,uint64_t now){
    return s.observedUs&&s.observedUs<=s.ticket.sampleUs&&s.builtUs>=s.ticket.sampleUs&&
        now>=s.builtUs&&s.maxThermalAgeUs&&now-s.observedUs<=s.maxThermalAgeUs&&
        latch.read(s.ticket,now,s.maxGyroAgeUs,true)==3;
}
inline bool predictThermalPoseSnapshot(const CloneThermalQualityLatch& latch,
    const ThermalPoseSnapshot& s,uint64_t now,PoseExtrapolationBudget budget,
    TaggedPosePrediction& out){
    if(!thermalPoseSnapshotCurrent(latch,s,now))return false;
    PoseExtrapolation p{};
    if(!extrapolatePose(s.q,s.rate,s.ticket.sampleUs,s.ticket.sampleUs,now,3,budget,p))return false;
    out={s.ticket,p};return true;
}
} // namespace ase
