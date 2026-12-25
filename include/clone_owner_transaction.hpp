#pragma once
#include "clone_visual_commit.hpp"
#include "clone_owner_mailbox.hpp"
namespace ase {
struct CloneOwnerReply {
    CloneTicket ticket;
    float row[3][4];
    uint64_t bankSeq;
    unsigned rank;
    bool captured,usable;
};
enum class OwnerVisualEvent { none, retry_clock, fault, unmatched, drained, invalidated, seed, skipped, accepted };
// Only the owner accesses m,p,n,clock,revision and the transaction object.
// Worker receives/replies through the mailbox only; never reads these fields.
// Caller supplies exact D/C from the owner poses and real gyro coverage.
// Caller must stop visual dispatch on fault. A logical discard does not release
// the worker's physical bank or lease; the next seed must replace the old bank.
template<template<class> class Queue>
class CloneOwnerTransaction {
public:
    using Mailbox=CloneOwnerMailbox<CloneVisualSnapshot,CloneOwnerReply,Queue>;
    explicit CloneOwnerTransaction(uint64_t age=50000):mailbox(age){}
    Mailbox mailbox;
    CloneVisualSnapshot active{};
    bool visualStopped() const {return stopped_;}
    // Irreversible for this transaction lifetime. Serialized owner only.
    // Stop before polling any subsequent ACK; never reset live queues.
    // The 6x6 inertial marginal, current pose/bias, epoch/time and revision survive.
    bool stopVisual(CloneVisualNominal& m,CloneCovariance& p,unsigned& n,CloneLifecycle& clock){
        if(stopped_)return false;
        stopped_=true;mailbox.abandon();discard(m,p,n,clock);active={};return true;
    }
    static void discard(CloneVisualNominal& m,CloneCovariance& p,unsigned& n,CloneLifecycle& clock){
        clock.discardVisual();clearInactive(p,6);n=6;
        m.reference=m.observation={1,0,0,0};
    }
    bool reset(uint64_t epoch,CloneVisualNominal& m,CloneCovariance& p,unsigned& n,CloneLifecycle& clock){
        if(stopped_)return false;
        CloneLifecycle next=clock;
        if(!next.reset(epoch)||!mailbox.reset(epoch))return false;
        clock=next;discard(m,p,n,clock);active={};return true;
    }
    // Stage metadata ONLY. No P copy, no mutation on send failure.
    // After send, only deterministic copies/stores, with n checked in advance.
    bool dispatch(uint64_t epoch,uint64_t seq,uint64_t stamp,uint64_t wall,bool bracket,
        uint64_t revision,uint64_t cal,const CloneVisualLinearization& l,
        CloneVisualNominal& m,CloneCovariance& p,unsigned& n,CloneLifecycle& clock){
        if(stopped_||mailbox.state()!=Mailbox::State::idle||active.ticket.seq||
           (n!=6&&n!=9)||(n==6)!=(clock.referenceSeq()==0))return false;
        CloneLifecycle next=clock;CloneVisualSnapshot candidate{};
        const auto kind=next.begin(epoch,seq,stamp,revision,cal,candidate.ticket);
        if(kind==CloneBegin::reject||!cloneVisualRotationValid(l.c)||
           (kind==CloneBegin::pair&&(n!=9||!cloneVisualRotationValid(l.d))))return false;
        const float qnorm=m.current.w*m.current.w+m.current.x*m.current.x+
            m.current.y*m.current.y+m.current.z*m.current.z;
        if(!(qnorm>=.99f&&qnorm<=1.01f))return false;
        candidate.linearization=l;
        if(!mailbox.dispatch(candidate,clock.time(),wall,bracket))return false;
        if(kind==CloneBegin::seed){
            // Old bank is logically abandoned, worker replaces it on seed.
            clearInactive(p,6);(void)augmentClone(p,6);n=9;
            m.reference=m.current;m.observation={1,0,0,0};
        }else{
            (void)augmentClone(p,9);n=12;m.observation=m.current;
        }
        clock=next;active=candidate;return true;
    }
    bool expire(uint64_t wall,CloneVisualNominal& m,CloneCovariance& p,unsigned& n,CloneLifecycle& clock){
        if(!mailbox.expire(wall))return false;
        discard(m,p,n,clock);active={};return true;
    }
    OwnerVisualEvent poll(uint64_t wall,uint64_t& revision,uint64_t cal,
        CloneVisualNominal& m,CloneCovariance& p,unsigned& n,CloneLifecycle& clock,
        float gate,float maxAngle,float maxBiasDelta,CloneUpdateScratch& scratch,
        CloneCorrection& result,ClonePairInnovationDiagnostic& diagnostic,
        uint64_t maxInputAge=50000,uint64_t maxResultAge=50000){
        diagnostic={};CloneOwnerReply reply{};
        using E=OwnerVisualEvent;
        switch(mailbox.poll(wall,reply)){
            case Mailbox::Poll::empty:return E::none;
            case Mailbox::Poll::retry_clock:return E::retry_clock;
            case Mailbox::Poll::queue_fault:return E::fault;
            case Mailbox::Poll::unmatched:return E::unmatched;
            case Mailbox::Poll::drained:return E::drained;
            case Mailbox::Poll::expired:
                discard(m,p,n,clock);active={};return E::invalidated;
            case Mailbox::Poll::timely:break;
        }
        // Defensive guard; normally abandon() makes a matching ACK drained.
        if(stopped_){discard(m,p,n,clock);active={};return E::drained;}
        const auto snap=active;active={};
        // Transport key alone is insufficient; malformed full tickets cannot
        // safely establish which reference/linearization the worker used.
        if(!snap.ticket.seq||!cloneSameTicket(snap.ticket,reply.ticket)){
            discard(m,p,n,clock);return E::invalidated;
        }
        if(!snap.ticket.refSeq){
            const auto f=clock.finish(reply.ticket,reply.captured,false,reply.bankSeq,
                revision,cal,maxInputAge,maxResultAge);
            if(n==9&&f==CloneFinish::seed)return E::seed;
            discard(m,p,n,clock);return E::invalidated;
        }
        const auto f=finishClonePairAtomicWithDiagnostic(m,p,n,clock,revision,cal,snap,
            reply.ticket,reply.captured,reply.usable,reply.bankSeq,reply.row,reply.rank,
            gate,maxAngle,maxBiasDelta,scratch,result,diagnostic,maxInputAge,maxResultAge);
        switch(f){
            case CloneVisualCommit::accepted:return E::accepted;
            case CloneVisualCommit::skipped:return E::skipped;
            case CloneVisualCommit::invalidated:return E::invalidated;
            default:discard(m,p,n,clock);return E::fault;
        }
    }
private:
    bool stopped_=false; // owner-only, not a cross-core stop signal
};
} // namespace ase
