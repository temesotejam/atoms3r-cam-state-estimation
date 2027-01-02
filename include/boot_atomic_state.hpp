#pragma once
#include "boot_deadline.hpp"
#include <limits>
#include <type_traits>
namespace ase {
// Experimental task-context boundary. State is private; owner prepares a copy
// outside lock. Value contains epoch, sampleUs, valid(). Caller binds both
// payloads to the same estimate, drains old ingress before ACK, and supplies
// a bounded non-reentrant clock and a verified tail bound. No ISR use.
struct BootStateStamp { uint64_t epoch, generation, revision, key; };
struct BootUncheckedCommit {
  template<class S,class V> static bool accept(const S&,const V&,uint64_t,uint64_t){return true;}
};
template<class State,class Value,class Lock,class CommitPolicy=BootUncheckedCommit> class BootAtomicState {
  static_assert(std::is_trivially_copyable<State>::value &&
                std::is_trivially_copyable<Value>::value,"fixed copy only");
  Lock lock_{};
  State state_{};
  Value value_{};
  uint64_t epoch_=0,generation_=0,ack_=0,revision_=0,key_=0,mark_=0;
  bool active_=false,continuous_=false;
  struct Guard { Lock& l; explicit Guard(Lock& x):l(x){l.lock();}
    ~Guard(){l.unlock();} Guard(const Guard&)=delete; };
  static uint64_t max(){return std::numeric_limits<uint64_t>::max();}
  bool clean() const {return epoch_&&generation_==ack_&&generation_!=max()&&revision_!=max();}
  bool same(BootStateStamp s) const {
    return clean()&&s.epoch==epoch_&&s.generation==generation_&&s.revision==revision_;
  }
  BootStateStamp stamp(uint64_t key=0) const {return {epoch_,generation_,revision_,key};}
  bool eligible(const Value& v,uint64_t now) const {
    return v.epoch==epoch_&&v.valid()&&v.sampleUs&&v.sampleUs>=mark_&&v.sampleUs<=now;
  }
  void store(const State& s,const Value& v){state_=s;value_=v;mark_=v.sampleUs;++revision_;continuous_=true;}
public:
  bool reset(uint64_t e){Guard g(lock_);if(e<=epoch_)return false;
    epoch_=e;generation_=ack_=revision_=key_=mark_=0;active_=continuous_=false;
    state_=State{};value_=Value{};return true;}
  bool gap(uint64_t e){Guard g(lock_);if(!epoch_||e!=epoch_)return false;
    if(generation_!=max())++generation_;
    active_=continuous_=false;value_=Value{};return true;}
  bool observe(uint64_t e,uint64_t& n){Guard g(lock_);if(!epoch_||e!=epoch_)return false;n=generation_;return true;}
  bool acknowledge(uint64_t e,uint64_t n){Guard g(lock_);
    if(!epoch_||e!=epoch_||n!=generation_||n==max())return false;
    ack_=n;return true;}
  bool begin(uint64_t e,uint64_t k){Guard g(lock_);
    if(!clean()||e!=epoch_||active_||k<=key_)return false;
    key_=k;active_=true;return true;}
  bool cancel(uint64_t e,uint64_t k){Guard g(lock_);
    if(!active_||e!=epoch_||k!=key_)return false;
    active_=false;return true;}
  bool prepare(uint64_t e,uint64_t k,BootStateStamp& out){Guard g(lock_);out={};
    if(!clean()||!active_||e!=epoch_||k!=key_)return false;
    out=stamp(k);return true;}
  bool checkout(State& out,BootStateStamp& token){Guard g(lock_);out=State{};token={};
    if(!clean()||!continuous_)return false;
    out=state_;token=stamp();return true;}
  template<class Clock> bool normal(BootStateStamp t,const State& s,const Value& v,Clock& clock,uint64_t tail=0){
    Guard g(lock_);if(t.key||!same(t)||!continuous_)return false;
    const uint64_t now=clock();
    if(!eligible(v,now)||!CommitPolicy::accept(s,v,now,tail))return false;
    store(s,v);return true;}
  template<class Clock> bool boot(uint64_t k,BootStateStamp t,const State& s,const Value& v,
      uint64_t start,uint64_t end,uint64_t ready,uint64_t entry,uint64_t tail,Clock& clock){
    Guard g(lock_);if(!active_||t.epoch!=epoch_||k!=key_||t.key!=k)return false;
    active_=false;const uint64_t now=clock();
    if(!same(t)||now<entry||!eligible(v,now)||!bootDeadline(start,end,ready,now,tail)||
       !CommitPolicy::accept(s,v,now,tail))return false;
    store(s,v);return true;}
  // Point-in-time snapshot, not a lease: later gaps may invalidate a copy.
  template<class Clock> bool read(uint64_t e,uint64_t age,Clock& clock,Value& out){
    Guard g(lock_);out=Value{};if(!continuous_||e!=epoch_||!age||!value_.valid())return false;
    const uint64_t now=clock();if(now<value_.sampleUs||now-value_.sampleUs>age)return false;
    out=value_;return true;}
};
}
