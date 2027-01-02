#pragma once
#include "async_imu.hpp"
namespace ase {
// Host-read timestamps, not hardware sample time. Point-in-time, not a lease.
struct BootPoseValue {
  uint64_t epoch, sampleUs, gyroUs;
  Quat q;
  bool valid() const {return epoch&&sampleUs&&gyroUs<=sampleUs;}
};
inline bool makeBootPoseValue(const AsyncTilt& s,uint64_t e,uint64_t now,BootPoseValue& out){
  out={}; AsyncPoseState p{};
  if(!e||!s.snapshot(now,p)||!p.stateUs||p.gyroUs>p.stateUs)return false;
  out={e,p.stateUs,p.gyroUs,p.q};return true;
}
// Use the exact clock sampled by Box::read under its lock; no second clock
// reading or estimator checkout. A later gap can still invalidate this copy.
// gyroAge must be <= AsyncTilt's 20ms freshness limit.
template<class Box,class Clock>
bool readFreshBootPose(Box& box,uint64_t e,uint64_t stateAge,uint64_t gyroAge,
                       Clock& clock,BootPoseValue& out){
  out={};if(!gyroAge||gyroAge>20000)return false;
  uint64_t now=0;
  auto capture=[&](){now=clock();return now;};
  BootPoseValue p{};
  if(!box.read(e,stateAge,capture,p)||!p.valid()||now<p.gyroUs||now-p.gyroUs>gyroAge)return false;
  out=p;return true;
}
}
