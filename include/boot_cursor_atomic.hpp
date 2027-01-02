#pragma once
#include "boot_event_ring.hpp"
#include "boot_pose_commit_policy.hpp"
namespace ase {
struct BootCursorState { AsyncTilt tilt; uint64_t next; };
template<uint64_t StateAge,uint64_t GyroAge> struct BootCursorPolicy {
  static bool accept(const BootCursorState& s,const BootPoseValue& v,uint64_t now,uint64_t tail){
    return BootPoseCommitPolicy<StateAge,GyroAge>::accept(s.tilt,v,now,tail);
  }
};
enum class BootAdvance { ok, no_events, unavailable, replay_rejected, commit_rejected };
struct BootAdvanceResult { BootAdvance code; BootReplayStatus replay; BootStateStamp stamp; uint64_t start,end; };
// Candidate adapter. One serialized ingress/advance owner; ring must stay
// immutable during advance. Independent ingress end counts failed deliveries.
// Control/read may run in other tasks. Clock is monotonic and non-reentrant
// under lock. No ISR. Boot seed/cut provenance remains the owner's obligation.
template<class Lock,uint64_t StateAge=5000,uint64_t GyroAge=20000> class BootCursorAtomic {
  BootAtomicState<BootCursorState,BootPoseValue,Lock,BootCursorPolicy<StateAge,GyroAge>> box_;
public:
  bool reset(uint64_t e){return box_.reset(e);}
  bool gap(uint64_t e){return box_.gap(e);}
  bool observe(uint64_t e,uint64_t& n){return box_.observe(e,n);}
  bool acknowledge(uint64_t e,uint64_t n){return box_.acknowledge(e,n);}
  bool begin(uint64_t e,uint64_t k){return box_.begin(e,k);}
  bool cancel(uint64_t e,uint64_t k){return box_.cancel(e,k);}
  bool prepare(uint64_t e,uint64_t k,BootStateStamp& t){return box_.prepare(e,k,t);}
  bool checkout(BootCursorState& s,BootStateStamp& t){return box_.checkout(s,t);}
  template<class Clock> bool boot(uint64_t k,BootStateStamp t,const AsyncTilt& seed,BootCursor cut,
      uint64_t start,uint64_t end,uint64_t ready,uint64_t entry,uint64_t tail,Clock& clock){
    BootPoseValue v{};
    if(cut.epoch!=t.epoch||!makeBootPoseValue(seed,t.epoch,entry,v))return false;
    return box_.boot(k,t,{seed,cut.next},v,start,end,ready,entry,tail,clock);
  }
  template<size_t N,class Clock> BootAdvanceResult advance(const BootEventRing<N>& ring,BootCursor ingress,
      Clock& clock,uint64_t tail=0){
    using A=BootAdvance; using R=BootReplayStatus;
    BootCursorState work{}; BootStateStamp t{};
    if(!box_.checkout(work,t))return {A::unavailable,R::ok,t,0,ingress.next};
    const uint64_t first=work.next,entry=clock();
    const auto status=ring.replayCheckedStatus({t.epoch,first},ingress,work.tilt,entry);
    if(status!=R::ok)return {A::replay_rejected,status,t,first,ingress.next};
    if(first==ingress.next)return {A::no_events,R::ok,t,first,ingress.next};
    BootPoseValue v{};
    if(!makeBootPoseValue(work.tilt,t.epoch,entry,v))return {A::replay_rejected,R::final_unavailable,t,first,ingress.next};
    work.next=ingress.next;
    auto monotonic=[&](){const uint64_t now=clock();return now<entry?uint64_t(0):now;};
    const bool ok=box_.normal(t,work,v,monotonic,tail);
    return {ok?A::ok:A::commit_rejected,R::ok,t,first,ingress.next};
  }
  template<class Clock> bool read(uint64_t e,Clock& clock,BootPoseValue& out){
    return readFreshBootPose(box_,e,StateAge,GyroAge,clock,out);
  }
};
}
