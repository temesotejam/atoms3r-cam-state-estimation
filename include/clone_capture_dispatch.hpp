#pragma once
#include "clone_history_atomic.hpp"
#include "clone_capture_pending.hpp"
#include "clone_owner_transaction.hpp"
#include "clone_pose_projection.hpp"
namespace ase {
// Copy from the producer's published Frame, tagging epoch/cal at capture.
// Do not tag queued old frames with the current epoch/cal at consumption.
// Current exact-worker contract uses raw driver_us for both lease and fusion.
enum class CaptureDispatch {
    sent, invalid, busy, past, beyond_horizon, deadline, wait_history,
    history_fault, projection, clock_fault, send_rejected
};
// Single owner; Now returns common monotonic microseconds, no callbacks that
// mutate owner/history. horizon is the caller's permitted logical advance.
// Retry wait_history/beyond_horizon only before passing the capture time;
// caller chooses drop policy and always advances IMU independently of images.
// If history commits a prefix, or projection/send/deadline fails after advance,
// clock.time() remains the actual committed time. Never roll q/P back or
// augment a clone without successful dispatch. No new persistent state.
template<template<class> class Queue,class Now>
CaptureDispatch dispatchCloneCapture(const CloneCaptureNotice& f,uint64_t cal,
    uint64_t horizon,uint64_t maxGap,uint64_t maxAge,uint64_t revision,Quat ci,
    const CloneGyroHistory& history,CloneOwnerTransaction<Queue>& tx,
    CloneVisualNominal& m,CloneCovariance& p,unsigned& n,CloneLifecycle& clock,
    float sg2,float sb2,CloneAtomicScratch& work,Now now){
    using R=CaptureDispatch;
    using Mailbox=typename CloneOwnerTransaction<Queue>::Mailbox;
    // Stopped visual owner: do not catch up history or build projections here.
    // IMU-only advancement remains the responsibility of the owner loop.
    if(tx.visualStopped())return R::busy;
    const uint64_t first=now();
    if(!f.epoch||f.epoch!=clock.epoch()||f.cal!=cal||!f.seq||!f.driverUs||
       f.receivedUs<f.driverUs||first<f.receivedUs||horizon>first||!maxAge)
        return R::invalid;
    if(first-f.driverUs>maxAge)return R::deadline;
    if(tx.mailbox.state()!=Mailbox::State::idle||tx.active.ticket.seq)return R::busy;
    if(f.driverUs<clock.time())return R::past;
    if(f.driverUs>horizon)return R::beyond_horizon;
    if((n!=6&&n!=9)||(n==6)!=(clock.referenceSeq()==0))return R::invalid;
    const auto a=advanceCloneWithHistory(history,f.epoch,f.driverUs,maxGap,
        m.current,p,n,clock,m.bias,sg2,sb2,work);
    if(a.status==GyroHistoryStatus::wait||a.status==GyroHistoryStatus::count)
        return R::wait_history;
    if(a.status!=GyroHistoryStatus::ok||a.reached!=f.driverUs||
       clock.time()!=f.driverUs)return R::history_fault;
    CloneVisualLinearization l{};
    if(!cloneBuildPoseLinearization(clock.referenceSeq()?m.reference:m.current,
        m.current,ci,l))return R::projection;
    // Sample wall again after the potentially expensive catch-up and projection.
    // This is send-attempt time, not an atomic guarantee across scheduler stalls;
    // transport checks ACK receipt age again before fusion.
    const uint64_t wall=now();
    if(wall<first)return R::clock_fault;
    if(wall-f.driverUs>maxAge)return R::deadline;
    return tx.dispatch(f.epoch,f.seq,f.driverUs,wall,true,revision,cal,l,m,p,n,clock)
        ?R::sent:R::send_rejected;
}
} // namespace ase
