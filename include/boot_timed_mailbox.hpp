#pragma once
#include "boot_deadline.hpp"
#include <type_traits>
namespace ase {
// Experimental single writer, task readers. Value is a self-contained snapshot
// with epoch, sampleUs, valid(). No ISR, callbacks or reentrant clock in lock.
// The caller owns permit consumption and prepares the candidate outside lock.
// This class does not commit the estimator or grant a lease to the reader.
template<class Value,class Lock> class BootTimedMailbox {
  static_assert(std::is_trivially_copyable<Value>::value,"value copy only");
  Lock lock_{};
  Value value_{};
  uint64_t epoch_=0,mark_=0;
  struct Guard {
    Lock& l;
    explicit Guard(Lock& x):l(x){l.lock();}
    ~Guard(){l.unlock();}
    Guard(const Guard&)=delete;
  };
  bool eligible(const Value& v) const {
    return epoch_&&v.epoch==epoch_&&v.valid()&&v.sampleUs&&v.sampleUs>=mark_;
  }
  void store(const Value& v){value_=v;mark_=v.sampleUs;}
public:
  BootTimedMailbox()=default;
  BootTimedMailbox(const BootTimedMailbox&)=delete;
  BootTimedMailbox& operator=(const BootTimedMailbox&)=delete;
  bool reset(uint64_t epoch){Guard g(lock_);if(epoch<=epoch_)return false;
    epoch_=epoch;mark_=0;value_=Value{};return true;}
  bool invalidate(uint64_t epoch){Guard g(lock_);if(!epoch_||epoch!=epoch_)return false;
    value_=Value{};return true;}
  bool publish(const Value& v){Guard g(lock_);if(!eligible(v))return false;
    store(v);return true;}
  template<class Clock> bool publishTimed(const Value& v,uint64_t start,uint64_t end,
      uint64_t ready,uint64_t entry,uint64_t tail,Clock& clock){
    Guard g(lock_);
    const uint64_t now=clock();
    if(now<entry||v.sampleUs>now||!eligible(v)||!bootDeadline(start,end,ready,now,tail))return false;
    store(v);return true;
  }
  // Same timebase. Point-in-time copy, then check age outside lock.
  template<class Clock> bool read(Clock& clock,uint64_t age,uint64_t expected,Value& out){
    Value copy{};
    {Guard g(lock_);copy=value_;}
    out=Value{};
    if(!copy.valid()||!copy.epoch||!copy.sampleUs||(expected&&expected!=copy.epoch)||!age)return false;
    const uint64_t now=clock();
    if(now<copy.sampleUs||now-copy.sampleUs>age)return false;
    out=copy;return true;
  }
};
}
