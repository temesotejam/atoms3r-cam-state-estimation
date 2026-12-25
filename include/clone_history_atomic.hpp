#pragma once
#include "clone_gyro_history.hpp"
#include "clone_atomic_propagation.hpp"
namespace ase {
// Single owner; history cannot change during this call. State and clock must
// already be initialized in the same epoch. Each interval is atomic, not the
// entire range. On apply_failed the committed prefix remains live.
inline GyroHistoryResult advanceCloneWithHistory(const CloneGyroHistory& history,
    uint64_t epoch,uint64_t target,uint64_t maxGap,Quat& q,CloneCovariance& p,
    unsigned n,CloneLifecycle& clock,Vec3 bias,float sg2,float sb2,
    CloneAtomicScratch& scratch){
    const uint64_t start=clock.time();
    if(!epoch||epoch!=clock.epoch())return {GyroHistoryStatus::epoch,start};
    if((n!=6&&n!=9&&n!=12)||!finite(bias)||!std::isfinite(sg2)||
       !std::isfinite(sb2)||sg2<0||sb2<0)return {GyroHistoryStatus::sample,start};
    return history.advance(epoch,start,target,maxGap,
        [&](uint64_t lo,uint64_t hi,const float (&w)[3]){
            return propagateCloneAtomic(q,p,n,clock,lo,hi,{w[0],w[1],w[2]},
                bias,sg2,sb2,scratch);
        });
}
} // namespace ase
