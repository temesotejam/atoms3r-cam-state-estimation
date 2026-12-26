#pragma once
#include "clone_gyro_history.hpp"
#include "clone_atomic_propagation.hpp"
namespace ase {
// Single owner only: take q/bias/revision/clock/history after a coherent
// correction/propagation commit. No concurrent writers during this call.
// This value is a nominal attitude, not a current covariance or position.
enum class CloneLiveStatus { invalid_anchor, invalid_time, stale_sample, history, ok };
struct CloneLiveOutput {
    uint64_t epoch,revision,anchorUs,sampleUs,ageUs;
    Quat q;
    CloneLiveStatus status;
    GyroHistoryStatus historyStatus;
    bool valid() const { return status==CloneLiveStatus::ok; }
};
// Every invocation starts from the given anchor (including the latest bias).
// The caller must publish the entire returned value, even on failure, under
// its own synchronization. Invalid results have zero metadata and zero q;
// no partially replayed quaternion can escape. No wall-time extrapolation.
inline CloneLiveOutput makeCloneLiveOutput(const CloneGyroHistory& history,
    const CloneLifecycle& clock,Quat anchor,Vec3 bias,uint64_t revision,
    uint64_t now,uint64_t maxGap,uint64_t maxAge){
    using S=CloneLiveStatus;
    using H=GyroHistoryStatus;
    CloneLiveOutput out{};
    const uint64_t epoch=clock.epoch(),start=clock.time();
    const float n=anchor.w*anchor.w+anchor.x*anchor.x+anchor.y*anchor.y+anchor.z*anchor.z;
    if(!(n>=.99f&&n<=1.01f)||!finite(bias))return out;
    if(!start||!maxAge||!maxGap||maxGap>20000||now<start){
        out.status=S::invalid_time;return out;
    }
    uint64_t end=0;
    out.historyStatus=history.latestTime(epoch,end);
    if(out.historyStatus!=H::ok){out.status=S::history;return out;}
    if(now<end){out.status=S::invalid_time;return out;}
    // The anchor is real but the retained gyro stream has not reached it.
    // advance(start,end) would report a reversed interval (time), not wait.
    // Classify the missing coverage explicitly before attempting replay.
    if(end<start){out.status=S::history;out.historyStatus=H::wait;return out;}
    if(now-end>maxAge){out.status=S::stale_sample;return out;}
    Quat q=anchor;
    const auto r=history.advance(epoch,start,end,maxGap,
        [&](uint64_t a,uint64_t b,const float (&w)[3]){
            const float omega[3]={w[0]-bias.x,w[1]-bias.y,w[2]-bias.z};
            Quat candidate;
            if(!cloneNominalCandidate(q,omega,float(b-a)*1e-6f,candidate))return false;
            q=candidate;return true;
        });
    out.historyStatus=r.status;
    if(r.status!=H::ok||r.reached!=end){out.status=S::history;return out;}
    // No nominal step ran at a zero-length anchor: normalize the local copy.
    if(start==end&&!normalize(q))return out;
    out.epoch=epoch;out.revision=revision;out.anchorUs=start;out.sampleUs=end;
    out.ageUs=now-end;out.q=q;out.status=S::ok;return out;
}
} // namespace ase
