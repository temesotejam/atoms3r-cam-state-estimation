#pragma once
#include "async_imu.hpp"
#include <cstddef>
#include <limits>
namespace ase {
struct BootEvent { uint64_t t; bool gyro; Vec3 v; };
struct BootCursor { uint64_t epoch, next; };
// Diagnostic only: owner must revalidate revision/epoch before acting on a failure.
enum class BootReplayStatus { ok, wrong_epoch, cursor_mismatch, history_lost,
                              future_event, invalid_event, final_unavailable };
// Single owner only; caller supplies independently maintained end cursor.
// A new epoch must be unique across all surviving cursors.
template<size_t N> class BootEventRing {
  static_assert(N>0,"nonzero capacity");
  struct Slot { uint64_t seq; BootEvent event; };
  Slot slots_[N];
  uint64_t epoch_,next_,last_=0;
  size_t head_=0,size_=0;
  bool bad_=false;
  size_t index(size_t offset) const {
    const size_t oldest=(head_>=size_)?head_-size_:N-(size_-head_);
    return offset<N-oldest?oldest+offset:offset-(N-oldest);
  }
public:
  BootEventRing(uint64_t epoch,uint64_t first):epoch_(epoch),next_(first) {}
  BootCursor cursor() const {return {epoch_,next_};}
  void gap(uint64_t epoch) {if(epoch==epoch_)bad_=true;}
  bool push(BootCursor at,const BootEvent& e) {
    if(at.epoch!=epoch_||bad_)return false;
    if(at.next!=next_||next_==std::numeric_limits<uint64_t>::max()||(size_&&e.t<last_)) {
      bad_=true;return false;
    }
    slots_[head_]={next_,e};
    if(++head_==N)head_=0;
    if(size_<N)++size_;
    ++next_;last_=e.t;return true;
  }
  // Preflight the entire range before touching the candidate.
  bool replay(BootCursor start,BootCursor end,AsyncTilt& candidate,uint64_t now) const {
    return replayImpl<false>(start,end,candidate,now)==BootReplayStatus::ok;
  }
  // Opt-in: a sequenced but unusable gyro is a continuity failure. A finite
  // accel may be consumed without a correction (first sample, norm or dt gate).
  bool replayChecked(BootCursor start,BootCursor end,AsyncTilt& candidate,uint64_t now) const {
    return replayCheckedStatus(start,end,candidate,now)==BootReplayStatus::ok;
  }
  BootReplayStatus replayCheckedStatus(BootCursor start,BootCursor end,AsyncTilt& candidate,uint64_t now) const {
    return replayImpl<true>(start,end,candidate,now);
  }
private:
  template<bool Strict>
  BootReplayStatus replayImpl(BootCursor start,BootCursor end,AsyncTilt& candidate,uint64_t now) const {
    using R=BootReplayStatus;
    if(start.epoch!=epoch_||end.epoch!=epoch_)return R::wrong_epoch;
    if(end.next!=next_||start.next>end.next)return R::cursor_mismatch;
    if(bad_||start.next<next_-size_)return R::history_lost;
    const size_t first=size_t(start.next-(next_-size_));
    for(size_t i=first;i<size_;++i) {
      const Slot& s=slots_[index(i)];
      if(s.seq!=next_-size_+i)return R::history_lost;
      if(s.event.t>now)return R::future_event;
    }
    AsyncTilt work=candidate;
    for(size_t i=first;i<size_;++i) {
      const BootEvent& e=slots_[index(i)].event;
      if(!Strict){if(e.gyro)work.gyro(e.t,e.v);else work.accel(e.t,e.v);continue;}
      if(!finite(e.v))return R::invalid_event;
      if(e.gyro){if(!work.gyro(e.t,e.v))return R::invalid_event;}
      else {
        uint64_t prev=0;
        if(work.lastAccelUs(prev)&&e.t<=prev)return R::invalid_event;
        work.accel(e.t,e.v);
        uint64_t consumed=0; AsyncPoseState at{};
        if(!work.lastAccelUs(consumed)||consumed!=e.t||
           !work.snapshot(e.t,at)||at.stateUs!=e.t)return R::invalid_event;
      }
    }
    AsyncPoseState state;
    if(!work.snapshot(now,state))return R::final_unavailable;
    candidate=work;return R::ok;
  }
};
}
