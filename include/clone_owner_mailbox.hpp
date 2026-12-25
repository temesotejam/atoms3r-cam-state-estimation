#pragma once
#include "clone_owner_transport.hpp"
#include <type_traits>
namespace ase {
// Queue<T> is a synchronized, fixed-capacity single-item value queue.
// Separate serialized owner/worker endpoints; no cross-task reads of state.
// Request/Reply have ticket.{epoch,seq,stamp}; full ticket validation is external.
template<class Request,class Reply,template<class> class Queue>
class CloneOwnerMailbox {
    static_assert(std::is_trivially_copyable<Request>::value,"request must copy by value");
    static_assert(std::is_trivially_copyable<Reply>::value,"reply must copy by value");
    Queue<Request> req_;
    Queue<Reply> ack_;
    CloneOwnerTransport owner_;
    OwnerFrameKey worker_{}; // worker-only; seq==0 means idle
    template<class M> static OwnerFrameKey key(const M& m){
        return {m.ticket.epoch,m.ticket.seq,m.ticket.stamp};
    }
    static bool same(OwnerFrameKey a,OwnerFrameKey b){
        return a.epoch==b.epoch&&a.seq==b.seq&&a.stamp==b.stamp;
    }
public:
    using State=CloneOwnerTransport::State;
    using End=CloneOwnerTransport::End;
    enum class Poll { empty, retry_clock, queue_fault, unmatched, timely, expired, drained };
    explicit CloneOwnerMailbox(uint64_t age=50000):owner_(age){}
    CloneOwnerMailbox(const CloneOwnerMailbox&)=delete;
    CloneOwnerMailbox& operator=(const CloneOwnerMailbox&)=delete;
    // Before either task starts; do not reset or destroy queues while live.
    bool init(){return req_.init()&&ack_.init();}
    // Owner only. Caller stages lifecycle/nominal/P changes before dispatch;
    // on success commits them without failure before processing any ACK.
    // Worker cannot inspect owner state; queue publication may wake it immediately.
    bool dispatch(const Request& m,uint64_t fusionTime,uint64_t wall,bool bracket){
        CloneOwnerTransport next=owner_;
        if(!next.begin(key(m),fusionTime,wall,bracket)||!req_.send(m))return false;
        owner_=next;return true;
    }
    bool reset(uint64_t epoch){return owner_.reset(epoch);}
    bool expire(uint64_t wall){return owner_.expire(wall);}
    // No queue reset: the worker still owes the original ACK.
    void abandon(){owner_.abandon();}
    State state()const{return owner_.state();}
    // Owner only; wall is receipt time. Preserve ACK on clock regression.
    // Peek then pop is safe only with one consumer and no queue overwrite/reset.
    // Caller must ignore out except for timely; expired/drained require reseed.
    Poll poll(uint64_t wall,Reply& out){
        if(!ack_.peek(out))return Poll::empty;
        CloneOwnerTransport next=owner_;
        const End e=next.complete(key(out),wall);
        if(e==End::bad_clock)return Poll::retry_clock;
        if(!ack_.receive(out))return Poll::queue_fault;
        owner_=next;
        switch(e){
            case End::timely:return Poll::timely;
            case End::expired:return Poll::expired;
            case End::drained:return Poll::drained;
            default:return Poll::unmatched;
        }
    }
    // Worker only. No subsequent receive until reply is queued successfully.
    bool receive(Request& out){
        if(worker_.seq||!req_.receive(out))return false;
        worker_=key(out);return true;
    }
    // Worker only, AFTER releasing every lease and ending all bank accesses.
    // If send fails, retain the identical ACK locally and retry; never overwrite.
    bool reply(const Reply& m){
        if(!worker_.seq||!same(worker_,key(m))||!ack_.send(m))return false;
        worker_={};return true;
    }
};
} // namespace ase
