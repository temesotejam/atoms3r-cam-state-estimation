#pragma once
#include "clone_event_wake.hpp"
#include "clone_worker_pump.hpp"
namespace ase {
template<class Step> struct CloneWorkerWakeResult { Step step; bool notified; };
// Notify only after ACK publication AND worker pending state retirement.
// Notify failure must never change pump state or cause ACK replay.
template<class Request,class Reply,class Mailbox,class Process,class Notify>
CloneWorkerWakeResult<typename CloneWorkerPump<Request,Reply>::Step>
stepCloneWorkerAndWake(CloneWorkerPump<Request,Reply>& pump,Mailbox& box,
    Process process,Notify notify){
    using S=typename CloneWorkerPump<Request,Reply>::Step;
    const S s=pump.step(box,process);
    return {s,(s==S::completed||s==S::retried)&&notify(CloneWakeBits::ack)};
}
} // namespace ase
