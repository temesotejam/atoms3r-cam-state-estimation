#pragma once
#include <cstdint>
#include <limits>
#include <type_traits>
namespace ase {
// Experimental task-context gate. Same lock linearizes detected gap, cancel,
// reset, acknowledgement and final commit. Never call back into this gate.
// Owner must drain/quarantine old input before ACK, and serialize its own work.
struct GapFenceToken { uint64_t epoch, key, generation; };
template<class Lock, class Generation = uint64_t> class BootGapFence {
  static_assert(std::is_integral<Generation>::value && std::is_unsigned<Generation>::value, "unsigned generation");
  Lock lock_{};
  uint64_t epoch_=0, lastKey_=0;
  Generation generation_=0, ack_=0;
  bool active_=false;
  struct Guard {
    Lock& l;
    explicit Guard(Lock& x):l(x){l.lock();}
    ~Guard(){l.unlock();}
    Guard(const Guard&)=delete;
  };
  bool clean() const {
    return generation_!=std::numeric_limits<Generation>::max() && generation_==ack_;
  }
public:
  bool reset(uint64_t epoch) {
    Guard g(lock_);
    if(epoch<=epoch_)return false;
    epoch_=epoch;lastKey_=0;generation_=ack_=0;active_=false;return true;
  }
  bool gap(uint64_t epoch) {
    Guard g(lock_);
    if(!epoch_||epoch!=epoch_)return false;
    if(generation_!=std::numeric_limits<Generation>::max())++generation_;
    active_=false;return true;
  }
  bool observe(uint64_t epoch,uint64_t& generation) {
    Guard g(lock_);
    if(!epoch_||epoch!=epoch_)return false;
    generation=generation_;return true;
  }
  bool acknowledge(uint64_t epoch,uint64_t observed) {
    Guard g(lock_);
    if(!epoch_||epoch!=epoch_||observed!=generation_||generation_==std::numeric_limits<Generation>::max())return false;
    ack_=generation_;return true;
  }
  bool begin(uint64_t epoch,uint64_t key,GapFenceToken& out) {
    Guard g(lock_);out=GapFenceToken{};
    if(!epoch_||epoch!=epoch_||active_||key<=lastKey_||!clean())return false;
    lastKey_=key;active_=true;out={epoch,key,generation_};return true;
  }
  bool cancel(uint64_t epoch,uint64_t key) {
    Guard g(lock_);
    if(!epoch_||epoch!=epoch_||!active_||key!=lastKey_)return false;
    active_=false;return true;
  }
  // Callback must be noexcept, bounded, non-blocking; it owns the final
  // revision/deadline checks and atomic estimator/snapshot update. False
  // must mean no mutation. Every eligible attempt consumes its token.
  template<class Commit> bool commit(const GapFenceToken& t,Commit&& fn) {
    static_assert(noexcept(fn()),"commit must be noexcept");
    Guard g(lock_);
    if(!epoch_||t.epoch!=epoch_||t.key!=lastKey_||!active_||t.generation!=generation_||!clean())return false;
    active_=false;return fn();
  }
};
}
