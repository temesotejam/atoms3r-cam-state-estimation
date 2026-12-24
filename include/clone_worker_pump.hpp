#pragma once
#include <type_traits>
namespace ase {
// Worker task only. One bounded step per caller wake; never spin on a full ACK
// queue. The processing callback must release all leases before returning.
// Do not reset/destroy this object while an ACK is pending.
template<class Request,class Reply> class CloneWorkerPump {
    static_assert(std::is_trivially_copyable<Request>::value,"request value");
    static_assert(std::is_trivially_copyable<Reply>::value,"reply value");
    Reply ack_{};
    bool pending_=false;
public:
    enum class Step { idle, completed, deferred, retried, still_pending };
    CloneWorkerPump()=default;
    CloneWorkerPump(const CloneWorkerPump&)=delete;
    CloneWorkerPump& operator=(const CloneWorkerPump&)=delete;
    bool pending()const{return pending_;}
    template<class Mailbox,class Process>
    Step step(Mailbox& box,Process process){
        if(pending_){
            if(!box.reply(ack_))return Step::still_pending;
            pending_=false;return Step::retried;
        }
        Request req{};
        if(!box.receive(req))return Step::idle;
        ack_=process(req);
        pending_=true;
        if(!box.reply(ack_))return Step::deferred;
        pending_=false;return Step::completed;
    }
};
} // namespace ase
