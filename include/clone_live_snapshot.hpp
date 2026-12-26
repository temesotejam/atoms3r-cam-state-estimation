#pragma once
#include <cstdint>
namespace ase {
// Single producer, multiple task-context readers. Storage must outlive calls.
// Value is a trivially copyable nominal pose snapshot; no references escape.
// The producer publishes failures as well as successes. No generation ordering
// is inferred here: the owner serializes reset, replay and publication.
enum class CloneLiveReadStatus { invalid, epoch, time, stale, ok };
template<class Value> struct CloneLiveRead {
    Value value{};
    CloneLiveReadStatus status=CloneLiveReadStatus::invalid;
    bool valid() const { return status==CloneLiveReadStatus::ok; }
};
template<class Value,class Lock> class CloneLiveSnapshotMailbox {
    Lock lock_{};
    Value value_{};
    struct Guard {
        Lock& lock;
        explicit Guard(Lock& l):lock(l){lock.lock();}
        ~Guard(){lock.unlock();}
        Guard(const Guard&)=delete;
    };
public:
    CloneLiveSnapshotMailbox()=default;
    CloneLiveSnapshotMailbox(const CloneLiveSnapshotMailbox&)=delete;
    CloneLiveSnapshotMailbox& operator=(const CloneLiveSnapshotMailbox&)=delete;
    void publish(const Value& value){Guard g(lock_);value_=value;}
    // expectedEpoch=0 means no epoch expectation. Clock must use the same
    // monotonic microsecond timebase, and is called AFTER releasing the lock.
    // Success is a point-in-time copy, not a lease across a concurrent reset.
    // Invalid reads expose no stale quaternion; the returned status is separate.
    template<class Clock> CloneLiveRead<Value> read(Clock nowUs,uint64_t maxAge,uint64_t expectedEpoch=0){
        Value copy{};
        {Guard g(lock_);copy=value_;}
        CloneLiveRead<Value> result;
        if(!copy.valid()||!copy.epoch||!copy.sampleUs)return result;
        if(expectedEpoch&&copy.epoch!=expectedEpoch){result.status=CloneLiveReadStatus::epoch;return result;}
        const uint64_t now=nowUs();
        if(!maxAge||now<copy.sampleUs){result.status=CloneLiveReadStatus::time;return result;}
        const uint64_t age=now-copy.sampleUs;
        if(age>maxAge){result.status=CloneLiveReadStatus::stale;return result;}
        copy.ageUs=age;
        result.value=copy;result.status=CloneLiveReadStatus::ok;return result;
    }
};
} // namespace ase
