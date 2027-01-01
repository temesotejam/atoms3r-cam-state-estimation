#pragma once
#include "rest_window.hpp"
#include "boot_deadline.hpp"
namespace ase {
// Experimental single-owner adapter. All times are common host-read us.
// A trusted issuer promises physical rest; this class cannot prove it.
struct BootKey { uint64_t epoch,seq; };
struct BootGrant { BootKey key; uint64_t lo,hi; };
class BootPermit {
  RestWindow rest_;
  uint64_t epoch_,seq_=0,start_=0,end_=0,ready_=0;
  Quat q_{}; Vec3 bias_{},w_{};
  enum class Phase { idle,collecting,pending } phase_=Phase::idle;
  bool matches(BootKey k) const {return phase_!=Phase::idle&&k.epoch==epoch_&&k.seq==seq_;}
  bool within(uint64_t t) const {return t>=start_&&t-start_<=3000000&&t<=end_;}
public:
  explicit BootPermit(uint64_t epoch):epoch_(epoch){}
  enum class Event { ignored,collecting,pending,rejected };
  bool resetEpoch(uint64_t e) {
    if(e<=epoch_)return false;
    epoch_=e;seq_=0;phase_=Phase::idle;return true;
  }
  bool begin(BootGrant g,uint64_t now) {
    if(phase_!=Phase::idle||g.key.epoch!=epoch_||g.key.seq<=seq_||
       now<g.lo||now-g.lo>100000||g.hi<now||g.hi-now<2000000)return false;
    seq_=g.key.seq;start_=now;end_=g.hi;rest_.start(now);phase_=Phase::collecting;return true;
  }
  bool cancel(BootKey k) {
    if(!matches(k))return false;
    phase_=Phase::idle;return true;
  }
  Event feed(BootKey k,uint64_t t,bool gyro,Vec3 w,bool accel,Vec3 a) {
    if(!matches(k))return Event::ignored;
    // Caller must apply before dispatching further samples for this transaction.
    if(phase_!=Phase::collecting||!within(t)){phase_=Phase::idle;return Event::rejected;}
    auto s=rest_.feedCovered(t,gyro,w,accel,a,q_,bias_);
    if(s==RestWindow::Status::rejected){phase_=Phase::idle;return Event::rejected;}
    if(s==RestWindow::Status::ready){ready_=t;w_=w;phase_=Phase::pending;return Event::pending;}
    return Event::collecting;
  }
  // Owner-only. Delayed expiry events carry the original key, not a new one.
  // now must be read at dispatch (not the timer's scheduled timestamp).
  bool expire(BootKey k,uint64_t now) {
    if(!matches(k)||!bootExpired(start_,end_,ready_,now,phase_==Phase::pending))return false;
    phase_=Phase::idle;return true;
  }
  // Clock returns common-clock microseconds; no reentry, exceptions or concurrent
  // access. Owner serializes cancellation/reset and all readers. tail is the
  // caller's verified bound from the second clock sample through visibility.
  // The helper cannot enforce this bound or global monotonicity by itself.
  template<class Clock>
  bool applyTimed(BootKey k,Clock& clock,uint64_t tail,AsyncTilt& live,BootKey& provenance) {
    if(!matches(k)||phase_!=Phase::pending)return false;
    phase_=Phase::idle;
    const uint64_t entry=clock();
    if(!bootDeadline(start_,end_,ready_,entry,tail))return false;
    AsyncTilt candidate;
    if(!candidate.reset(q_,bias_)||!candidate.gyro(ready_,w_))return false;
    const uint64_t late=clock();
    if(late<entry||!bootDeadline(start_,end_,ready_,late,tail))return false;
    live=candidate;provenance=k;return true;
  }
  // Failed or mismatched completion must not modify live estimator or provenance.
  // Matching pending completion consumes the transaction even on failure.
  bool apply(BootKey k,uint64_t now,AsyncTilt& live,BootKey& provenance) {
    if(!matches(k)||phase_!=Phase::pending)return false;
    phase_=Phase::idle;
    if(!within(now)||now<ready_||now-ready_>20000)return false;
    AsyncTilt candidate;
    if(!candidate.reset(q_,bias_)||!candidate.gyro(ready_,w_)||!candidate.fresh(now))return false;
    live=candidate;provenance=k;return true;
  }
};
}
