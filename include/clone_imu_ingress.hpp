#pragma once
#include <cstdint>
#include <cstddef>
#include <type_traits>
#include "clone_gyro_history.hpp"
namespace ase {
// Task-context producer; sequence advances for EVERY acquired sample, even
// on a full queue. Unknown hardware discontinuity must be explicitly marked
// or coordinated through an epoch reset. No sequence wrap within an epoch.
struct CloneImuRecord {
    uint64_t epoch,seq,stamp;
    float w[3];
    bool broken;
};
// Fixed FIFO: drop newest, no tick wait. Lock covers just one copy and indices.
// No reset/flush while producer is active; old epochs are drained by owner.
template<unsigned Capacity,class Lock> class CloneImuIngress {
    static_assert(Capacity>0,"nonempty queue required");
    static_assert(std::is_trivially_copyable<CloneImuRecord>::value,"record must be copyable");
    Lock lock_{};
    CloneImuRecord records_[Capacity]{};
    unsigned head_=0,count_=0;
    struct Guard {
        Lock& lock;
        explicit Guard(Lock& l):lock(l){lock.lock();}
        ~Guard(){lock.unlock();}
        Guard(const Guard&)=delete;
    };
public:
    CloneImuIngress()=default;
    CloneImuIngress(const CloneImuIngress&)=delete;
    CloneImuIngress& operator=(const CloneImuIngress&)=delete;
    bool send(const CloneImuRecord& v){
        Guard g(lock_);
        if(count_==Capacity)return false;
        records_[(head_+count_)%Capacity]=v;++count_;return true;
    }
    bool receive(CloneImuRecord& v){
        Guard g(lock_);
        if(!count_)return false;
        v=records_[head_];head_=(head_+1)%Capacity;--count_;return true;
    }
};
enum class CloneImuAccept { ok, epoch, sequence, sample };
struct CloneImuDrain { unsigned dequeued,accepted,epochRejected,sequenceRejected,sampleRejected,broken; };
// Single owner only: this adapter is the sole writer to its history. Reset
// must be coordinated with lifecycle/mailbox separately; never auto-adopt an
// epoch from a queued record. A rejected new sample leaves lastSeq unchanged.
class CloneImuHistoryIngress {
    uint64_t epoch_=0,lastSeq_=0;
public:
    bool reset(CloneGyroHistory& h,uint64_t epoch){
        if(!epoch||epoch<=epoch_||!h.reset(epoch))return false;
        epoch_=epoch;lastSeq_=0;return true;
    }
    CloneImuAccept accept(CloneGyroHistory& h,const CloneImuRecord& v,bool& broken){
        broken=false;
        if(!epoch_||v.epoch!=epoch_)return CloneImuAccept::epoch;
        if(!v.seq||v.seq<=lastSeq_)return CloneImuAccept::sequence;
        const bool gap=v.broken||(lastSeq_&&v.seq-lastSeq_!=1);
        if(!h.push(epoch_,v.stamp,v.w[0],v.w[1],v.w[2],gap))return CloneImuAccept::sample;
        lastSeq_=v.seq;broken=gap;return CloneImuAccept::ok;
    }
    // Budget includes rejected records; no unbounded drain even during reset.
    template<class Queue> CloneImuDrain drain(Queue& q,CloneGyroHistory& h,unsigned budget){
        CloneImuDrain r{};CloneImuRecord v{};
        while(r.dequeued<budget&&q.receive(v)){
            ++r.dequeued;bool broken=false;
            switch(accept(h,v,broken)){
            case CloneImuAccept::ok: ++r.accepted;if(broken)++r.broken;break;
            case CloneImuAccept::epoch: ++r.epochRejected;break;
            case CloneImuAccept::sequence: ++r.sequenceRejected;break;
            case CloneImuAccept::sample: ++r.sampleRejected;break;
            }
        }
        return r;
    }
};
} // namespace ase
