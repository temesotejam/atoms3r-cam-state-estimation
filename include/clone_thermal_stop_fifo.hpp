#pragma once
#include <cstdint>
#include <type_traits>
namespace ase {
// Task-context fixed FIFO, one producer and one owner. Lock must provide
// cross-core mutual exclusion. Never clear while producer may be active.
template<class Record,unsigned Capacity,class Lock> class CloneThermalStopFifo {
    static_assert(Capacity>0,"positive capacity");
    static_assert(std::is_trivially_copyable<Record>::value,"copyable record");
    Lock lock_{};
    Record data_[Capacity]{};
    unsigned head_=0,count_=0;
    struct Guard { Lock& l; explicit Guard(Lock& x):l(x){l.lock();} ~Guard(){l.unlock();} };
public:
    CloneThermalStopFifo()=default;
    CloneThermalStopFifo(const CloneThermalStopFifo&)=delete;
    CloneThermalStopFifo& operator=(const CloneThermalStopFifo&)=delete;
    bool send(const Record& v){ Guard g(lock_); if(count_==Capacity)return false;
        data_[(head_+count_)%Capacity]=v; ++count_; return true; }
    bool receive(Record& v){ Guard g(lock_); if(!count_)return false;
        v=data_[head_]; head_=(head_+1)%Capacity; --count_; return true; }
    bool empty(){ Guard g(lock_); return count_==0; }
};
struct ThermalStopAck { uint64_t epoch,nonce,finalAttemptSeq,finalAttemptStamp; };
enum class ThermalStopCheck { waiting, mismatch, tail_missing, ready };
// Owner-only check; ACK must be published AFTER producer's last send attempt
// and after it has stopped touching the queue. The producer must remain parked.
// empty() before matching ACK cannot establish quiescence. No reset/clear API.
// lastAcceptedStamp is the stamp of an accepted record (0 if none), not seed.
// The ingress object provides tailComplete(epoch,seq), as in #162.
class CloneThermalStopFence {
    uint64_t epoch_=0,nonce_=0;
    bool pending_=false;
public:
    bool request(uint64_t epoch,uint64_t nonce){
        if(pending_||!epoch||epoch<epoch_||!nonce||nonce<=nonce_)return false;
        epoch_=epoch;nonce_=nonce;pending_=true;return true;
    }
    template<class Queue,class Ingress>
    ThermalStopCheck check(const ThermalStopAck& ack,Queue& queue,const Ingress& ingress,
                           uint64_t lastAcceptedStamp) const {
        using R=ThermalStopCheck;
        if(!pending_||ack.epoch!=epoch_||ack.nonce!=nonce_)return R::mismatch;
        if((ack.finalAttemptSeq==0)!=(ack.finalAttemptStamp==0))return R::mismatch;
        if(!queue.empty())return R::waiting;
        if(!ingress.tailComplete(epoch_,ack.finalAttemptSeq)||
           lastAcceptedStamp!=ack.finalAttemptStamp)return R::tail_missing;
        return R::ready;
    }
    // Call only after serialized owner handling, including fault/reset policy.
    // Finishing does not permit reuse of a nonce or certify restart continuity.
    bool finish(uint64_t nonce){if(!pending_||nonce!=nonce_)return false;pending_=false;return true;}
};
} // namespace ase
