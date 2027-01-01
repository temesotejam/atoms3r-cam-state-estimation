#pragma once
#include "boot_permit.hpp"
#include "boot_event_ring.hpp"
#include <new>
namespace ase {
// Experimental single-owner adapter: all ingress, control and publication are
// serialized; clock callback is non-reentrant. One lifetime per unique epoch.
// The entire ready batch (gyro then accel) belongs to the private seed.
template<size_t N> class BootReplayOwner {
  BootPermit permit_;
  BootEventRing<N> ring_;
  AsyncTilt seed_;
  BootGrant grant_{};
  BootCursor cut_;
  uint64_t next_,start_=0,ready_=0,last_=0;
  bool have_=false;
  enum class Phase { idle,collecting,pending } phase_=Phase::idle;
  bool matches(BootKey k) const {
    return phase_!=Phase::idle&&k.epoch==grant_.key.epoch&&k.seq==grant_.key.seq;
  }
  void release() {
    if(phase_==Phase::collecting)permit_.cancel(grant_.key);
    phase_=Phase::idle;
  }
  bool record(uint64_t t,bool gyro,Vec3 v) {
    const BootCursor at={cut_.epoch,next_++}; // independent of push success
    return phase_!=Phase::pending||ring_.push(at,{t,gyro,v});
  }
public:
  BootReplayOwner(uint64_t epoch,uint64_t first=0):permit_(epoch),ring_(epoch,first),cut_{epoch,first},next_(first){}
  BootReplayOwner(const BootReplayOwner&)=delete;
  BootReplayOwner& operator=(const BootReplayOwner&)=delete;
  bool begin(BootGrant g,uint64_t now) {
    if(phase_!=Phase::idle||(have_&&now<last_)||next_==std::numeric_limits<uint64_t>::max()||!permit_.begin(g,now))return false;
    grant_=g;start_=now;phase_=Phase::collecting;return true;
  }
  bool pending() const {return phase_==Phase::pending;}
  bool cancel(BootKey k) {if(!matches(k))return false;release();return true;}
  // A reported ingress loss invalidates the transaction, not the live estimate.
  void gap() {release();}
  bool expire(BootKey k,uint64_t now) {
    if(!matches(k)||!bootExpired(start_,grant_.hi,ready_,now,pending()))return false;
    release();return true;
  }
  bool feed(uint64_t t,bool gyro,Vec3 w,bool accel,Vec3 a) {
    const unsigned n=unsigned(gyro)+unsigned(accel);
    if(!n)return false;
    if((have_&&t<last_)||n>std::numeric_limits<uint64_t>::max()-next_){release();return false;}
    last_=t;have_=true;
    // Do not short-circuit: both delivered events get their own sequence.
    const bool gOk=!gyro||record(t,true,w);
    const bool aOk=!accel||record(t,false,a);
    if(!gOk||!aOk){release();return false;}
    if(phase_!=Phase::collecting)return true;
    const auto e=permit_.feed(grant_.key,t,gyro,w,accel,a);
    if(e==BootPermit::Event::collecting)return true;
    if(e!=BootPermit::Event::pending){release();return false;}
    BootKey origin{};
    if(!permit_.apply(grant_.key,t,seed_,origin)){release();return false;}
    ready_=t;cut_.next=next_;
    // Reconstruct in place, no heap and no copying uninitialized ring slots.
    ring_.~BootEventRing<N>();
    new (&ring_) BootEventRing<N>(cut_.epoch,cut_.next);
    phase_=Phase::pending;return true;
  }
  // watermark is the independently maintained last published state time in the
  // same continuity interval. Its correctness is the caller's responsibility.
  // tail is a verified bound, not enforced by this helper.
  template<class Clock>
  bool publish(BootKey k,Clock& clock,uint64_t tail,bool haveWatermark,uint64_t watermark,
               AsyncTilt& live,BootKey& provenance) {
    if(!matches(k)||!pending())return false;
    release();
    const uint64_t entry=clock();
    if(!bootDeadline(start_,grant_.hi,ready_,entry,tail))return false;
    AsyncTilt work=seed_;
    if(!ring_.replay(cut_,{cut_.epoch,next_},work,entry))return false;
    AsyncPoseState s;
    if(!work.snapshot(entry,s)||(haveWatermark&&s.stateUs<watermark))return false;
    const uint64_t late=clock();
    if(late<entry||!bootDeadline(start_,grant_.hi,ready_,late,tail))return false;
    live=work;provenance=k;return true;
  }
};
}
