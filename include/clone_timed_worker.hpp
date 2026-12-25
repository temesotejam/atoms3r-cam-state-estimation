#pragma once
#include "clone_pipeline_wake_worker.hpp"
#include "clone_wake_deadline.hpp"
namespace ase {
// Single worker only; lifetime must match its pump. 0 = inactive,
// UINT64_MAX = fault (unrepresentable deadline / bad clock). Do not discard ACK.
struct CloneAckRetry {
    uint64_t due=0;
    bool schedule(uint64_t start,uint64_t finish,uint64_t interval){
        if(finish<start||!interval||interval>=UINT64_MAX-finish){
            due=UINT64_MAX;return false;
        }
        due=finish+interval;return true;
    }
};
enum class CloneTimedAction { ran, wait_retry, fault };
template<class Step> struct CloneTimedResult {
    CloneTimedAction action; Step step; bool notified;
};
// Clock must be monotonic us. One attempt at most per invocation, even late.
// Retry measured from FAILED send completion, not from last planned deadline.
// A fault is diagnostic, not permission to reset the pump or reclaim its bank.
template<class Request,class Reply,class Box,class Process,class Notify,class Clock>
CloneTimedResult<typename CloneWorkerPump<Request,Reply>::Step>
stepTimedCloneWorker(CloneAckRetry& retry,CloneWorkerPump<Request,Reply>& pump,
    Box& box,Process process,Notify notify,Clock clock,uint64_t interval){
    using S=typename CloneWorkerPump<Request,Reply>::Step;
    using A=CloneTimedAction;
    if(!interval||retry.due==UINT64_MAX||pump.pending()!=(retry.due!=0))
        return {A::fault,S::idle,false};
    const uint64_t now=clock();
    if(now==UINT64_MAX)return {A::fault,S::idle,false};
    if(pump.pending()&&now<retry.due)return {A::wait_retry,S::idle,false};
    const auto r=stepCloneWorkerAndWake(pump,box,process,notify);
    if(!pump.pending()){retry.due=0;return {A::ran,r.step,r.notified};}
    if(!retry.schedule(now,clock(),interval))return {A::fault,r.step,r.notified};
    return {A::ran,r.step,r.notified};
}
struct CloneTimedWait { bool valid; bool notification; uint32_t ticks; };
// Pending ACK => ignore ordinary notification wakeups, but retain a finite
// cap for diagnostics and cooperative stop checks. Fault => bounded wait.
// Caller checks shutdown on return; never destroy a pending pump.
inline CloneTimedWait cloneTimedWait(const CloneAckRetry& retry,bool pending,
    uint64_t now,uint32_t tickHz,uint32_t capTicks){
    const bool consistent=pending==(retry.due!=0);
    const auto p=cloneWakeWaitPlan(now,pending&&consistent?retry.due:cloneNoWakeDeadline,
        tickHz,capTicks);
    return {p.valid,!pending&&consistent,p.ticks};
}
} // namespace ase
