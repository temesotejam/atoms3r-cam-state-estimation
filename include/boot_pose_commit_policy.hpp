#pragma once
#include "boot_atomic_state.hpp"
#include "boot_pose_freshness.hpp"
namespace ase {
// All times are host observation times. tail is a verified upper bound from
// the lock-held clock sample through publication, not a measured duration.
// The default zero tail checks only the sampled instant.
template<uint64_t StateAge=20000,uint64_t GyroAge=20000> struct BootPoseCommitPolicy {
  static_assert(StateAge>0&&GyroAge>0&&GyroAge<=20000,"invalid age budget");
  static bool accept(const AsyncTilt& s,const BootPoseValue& v,uint64_t now,uint64_t tail){
    if(!v.valid()||v.sampleUs>now||tail>std::numeric_limits<uint64_t>::max()-now)return false;
    const uint64_t sa=now-v.sampleUs,ga=now-v.gyroUs;
    if(sa>StateAge||ga>GyroAge||tail>StateAge-sa||tail>GyroAge-ga)return false;
    AsyncPoseState p{};
    return s.snapshot(now,p)&&p.stateUs==v.sampleUs&&p.gyroUs==v.gyroUs&&
      p.q.w==v.q.w&&p.q.x==v.q.x&&p.q.y==v.q.y&&p.q.z==v.q.z;
  }
};
template<class Lock,uint64_t StateAge=20000,uint64_t GyroAge=20000>
using BootPoseAtomicState=BootAtomicState<AsyncTilt,BootPoseValue,Lock,BootPoseCommitPolicy<StateAge,GyroAge>>;
}
