#pragma once
#include "clone_owner_transaction.hpp"
#include "clone_thermal_gyro_history.hpp"
namespace ase {
enum class ThermalOwnerRebase { ok, admission, busy, invariant, history, reset_rejected };
// Independent candidate. Owner-only; external producers must be stopped and
// acknowledged, capture admission closed, ingress drained and publication
// serialized. A caller flag is NOT a cross-core synchronization primitive.
// If a worker is pending, abandon/expire and drain its ACK separately first.
// Never reset live queues or publish any intermediate state.
// q/P must already be propagated to the last gyro boundary in the OLD model.
// The residual coordinate translation treats both calibration models as fixed;
// it does not certify uncertainty of the new thermal coefficients.
template<template<class> class Queue>
ThermalOwnerRebase rebaseCloneThermalOwner(CloneOwnerTransaction<Queue>& tx,
    CloneThermalGyroHistory& history,CloneVisualNominal& m,CloneCovariance& p,
    unsigned& n,CloneLifecycle& clock,uint64_t& revision,uint64_t newEpoch,
    uint64_t boundary,uint64_t maxAge,ThermalBiasSample replacement,
    float maxRateJump,bool producersQuiesced){
    using R=ThermalOwnerRebase;
    if(!producersQuiesced)return R::admission;
    if(tx.visualStopped()||tx.mailbox.state()!=CloneOwnerTransport::State::idle||
       tx.active.ticket.seq)return R::busy;
    const uint64_t oldEpoch=clock.epoch();
    const float norm=m.current.w*m.current.w+m.current.x*m.current.x+
        m.current.y*m.current.y+m.current.z*m.current.z;
    if(!oldEpoch||newEpoch<=oldEpoch||clock.time()!=boundary||
       revision==UINT64_MAX||!(norm>=.99f&&norm<=1.01f)||!finite(m.bias)||
       (n!=6&&n!=9)||(n==6)!=(clock.referenceSeq()==0))return R::invariant;
    // Copy only the small fixed history, not P or the mailbox. Rebase can fail.
    // This scratch costs sizeof(history) on the caller stack at calibration only.
    CloneThermalGyroHistory staged=history;
    float b[3]={m.bias.x,m.bias.y,m.bias.z};
    if(!staged.rebaseAtLatest(oldEpoch,newEpoch,boundary,maxAge,replacement,b,maxRateJump))
        return R::history;
    // Existing reset stages clock, checks transport epoch, then drops clones.
    // If it fails neither history nor residual/revision has been changed.
    if(!tx.reset(newEpoch,m,p,n,clock))return R::reset_rejected;
    history=staged;m.bias={b[0],b[1],b[2]};++revision;
    // Current q, inertial 6x6 marginal, clock time and accumulated quality
    // are not reset. Producer/ingress epoch and public snapshot must be
    // switched by the serialized caller before reopening admission.
    return R::ok;
}
} // namespace ase
