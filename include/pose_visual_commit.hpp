#pragma once
#include <cstdint>
#include <cstddef>
#include <limits>
namespace ase {
// One non-reentrant worker per gate, one independent result channel.
// Clock is a nonblocking monotonic us source, callable under Lock.
// Frame driver_us must already be validated in that clock domain.
// Work is nonthrowing, has no externally visible side effects, retains no pointers.
// Lock protects only small metadata; never held while calling the pool or Work.
template<class Lock> class PoseVisualCommit {
    struct Guard {
        Lock& l; explicit Guard(Lock& x):l(x){l.lock();}
        ~Guard(){l.unlock();} Guard(const Guard&)=delete;
    };
public:
    enum class Status { accepted, denied, empty, rejected, late, stale, revoked };
    struct Result { uint64_t seq=0, stamp=0, finish=0, generation=0; uint32_t value=0; };
private:
    Lock lock_{};
    Result latest_{};
    uint64_t generation_=1;
    bool busy_=false, stopped_=false, valid_=false;
    static bool fresh(uint64_t now,uint64_t stamp,uint64_t age){return now>=stamp&&now-stamp<age;}
public:
    // Invalidates old snapshots; existing worker must return normally.
    void invalidate(){Guard g(lock_);valid_=false;
        if(generation_==std::numeric_limits<uint64_t>::max())stopped_=true;
        else ++generation_;
    }
    void stop(){Guard g(lock_);stopped_=true;valid_=false;}
    bool retired(){Guard g(lock_);return stopped_&&!busy_;}
    template<class Clock> bool snapshot(Clock& clock,uint64_t age,Result& out){
        Guard g(lock_);const auto now=clock();
        if(!valid_||!fresh(now,latest_.stamp,age)||now<latest_.finish)return false;
        out=latest_;return true;
    }
    // exactSeq=0 selects latest; otherwise exact (no newer-frame fallback).
    // budget includes anticipated work + release; actual finish still checked.
    template<class Pool,class Clock,class Work>
    Status run(Pool& pool,std::size_t client,Clock& clock,Work work,
               uint64_t deadline,uint64_t age,uint64_t budget,
               uint64_t exactSeq=0,uint64_t exactStamp=0){
        uint64_t token;
        {Guard g(lock_);const auto now=clock();
         if(stopped_||busy_||now>=deadline||budget>=deadline-now)return Status::denied;
         busy_=true;token=generation_;}
        Result candidate{};Status status=Status::rejected;
        auto reader=[&](const uint8_t* data,std::size_t n,const typename Pool::Frame& f){
            {Guard g(lock_);const auto now=clock();
             if(stopped_||generation_!=token){status=Status::revoked;return;}
             if(now>=deadline||budget>=deadline-now){status=Status::late;return;}
             if(!fresh(now,f.driver_us,age)){status=Status::stale;return;}
             if(!f.sequence||(latest_.generation==token&&f.sequence<=latest_.seq))return;}
            candidate.seq=f.sequence;candidate.stamp=f.driver_us;candidate.generation=token;
            if(work(data,n,candidate.value))status=Status::accepted;
        };
        const bool leased=exactSeq?pool.readExact(client,exactSeq,exactStamp,reader):pool.read(client,reader);
        // RAII lease has ended. Publication and stop/invalidate share one lock.
        {Guard g(lock_);const auto now=clock();
         if(stopped_||generation_!=token)status=Status::revoked;
         else if(!leased)status=Status::empty;
         else if(now>=deadline)status=Status::late;
         else if(status==Status::accepted){
             if(!fresh(now,candidate.stamp,age))status=Status::stale;
             else {candidate.finish=now;latest_=candidate;valid_=true;}
         }
         busy_=false;}
        return status;
    }
};
} // namespace ase
