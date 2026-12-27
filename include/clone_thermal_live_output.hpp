#pragma once
#include "clone_thermal_gyro_history.hpp"
#include "tilt.hpp"
namespace ase {
enum class ThermalLiveStatus { invalid_anchor, invalid_time, stale_sample, history, temperature, ok };
struct ThermalLiveOutput {
    uint64_t epoch,revision,anchorUs,sampleUs,ageUs;
    Quat q;
    ThermalLiveStatus status;
    ThermalHistoryStatus historyStatus;
    ThermalQuality quality;
    bool valid() const {return status==ThermalLiveStatus::ok;}
};
inline ThermalQuality worstThermalQuality(ThermalQuality a,ThermalQuality b){
    return static_cast<int>(a)>static_cast<int>(b)?a:b;
}
inline bool degradedThermalQuality(ThermalQuality q){return q==ThermalQuality::stale||q==ThermalQuality::missing;}
// Single owner. Anchor quality describes its accumulated propagation since an
// explicitly validated re-anchor; none means no thermal-dependent interval,
// unknown provenance must be passed as missing. No automatic quality recovery.
// Step has cloneNominalCandidate signature and must not mutate external state.
// Valid means nominal output, not a covariance/accuracy guarantee.
template<class Step>
ThermalLiveOutput makeCloneThermalLiveOutput(const CloneThermalGyroHistory& h,
    uint64_t epoch,uint64_t start,Quat anchor,Vec3 residual,uint64_t revision,
    uint64_t now,uint64_t maxGap,uint64_t maxGyroAge,uint64_t maxThermalAge,
    ThermalQuality anchorQuality,bool requireFresh,Step step){
    using S=ThermalLiveStatus;using H=ThermalHistoryStatus;
    ThermalLiveOutput out{};
    const float n=anchor.w*anchor.w+anchor.x*anchor.x+anchor.y*anchor.y+anchor.z*anchor.z;
    if(!(n>=.99f&&n<=1.01f)||!finite(residual))return out;
    if(!start||now<start||!maxGap||maxGap>20000||!maxGyroAge||!maxThermalAge){out.status=S::invalid_time;return out;}
    uint64_t end=0;out.historyStatus=h.latestTime(epoch,end);
    if(out.historyStatus!=H::ok){out.status=S::history;return out;}
    if(now<end){out.status=S::invalid_time;return out;}
    if(end<start){out.status=S::history;out.historyStatus=H::wait;return out;}
    if(now-end>maxGyroAge){out.status=S::stale_sample;return out;}
    if(requireFresh&&degradedThermalQuality(anchorQuality)){
        out.status=S::temperature;out.quality=anchorQuality;return out;
    }
    Quat q=anchor;
    const auto r=h.advance(epoch,start,end,maxGap,maxThermalAge,requireFresh,
        [&](uint64_t a,uint64_t b,const float (&w)[3]){
            const float omega[3]={w[0]-residual.x,w[1]-residual.y,w[2]-residual.z};
            Quat candidate{};
            if(!step(q,omega,float(b-a)*1e-6f,candidate))return false;
            q=candidate;return true;
        });
    out.historyStatus=r.status;out.quality=worstThermalQuality(anchorQuality,r.quality);
    if(r.status!=H::ok||r.reached!=end){out.status=r.status==H::temperature?S::temperature:S::history;return out;}
    if(start==end&&!normalize(q))return out;
    out.epoch=epoch;out.revision=revision;out.anchorUs=start;out.sampleUs=end;
    out.ageUs=now-end;out.q=q;out.status=S::ok;return out;
}
} // namespace ase
