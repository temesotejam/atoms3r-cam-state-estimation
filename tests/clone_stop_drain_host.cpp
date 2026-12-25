#include "clone_stop_drain.hpp"
#include "clone_owner_mailbox.hpp"
#include "clone_worker_pump.hpp"
#include <cassert>
#include <cstdio>
#include <functional>
#include <thread>
using namespace ase;
struct Request {OwnerFrameKey ticket;};
struct Reply {OwnerFrameKey ticket;};
// Sequential single-slot queue; callback deliberately interleaves owner
// consumption with the worker's send epilogue. Not an RTOS queue test.
template<class T> struct Queue {
    T value{}; bool full=false;
    static unsigned failures;
    static std::function<void()> afterSend;
    bool init(){full=false;return true;}
    bool send(const T& v){
        if(failures){--failures;return false;}
        if(full)return false;
        value=v;full=true;
        if(afterSend)afterSend();
        return true;
    }
    bool peek(T& v){if(!full)return false;v=value;return true;}
    bool receive(T& v){if(!peek(v))return false;full=false;return true;}
};
template<class T> unsigned Queue<T>::failures=0;
template<class T> std::function<void()> Queue<T>::afterSend;
using Box=CloneOwnerMailbox<Request,Reply,Queue>;
using Pump=CloneWorkerPump<Request,Reply>;
int main(){
    unsigned scenarios=0,attempts=0;
    for(unsigned failures=0;failures<=100;++failures){
        for(unsigned late=0;late<2;++late){
            Box box; Pump pump; CloneStopDrain stop;
            assert(box.init()&&box.reset(1));
            assert(stop.ownerMayDispatch());
            assert(box.dispatch({{1,1,100}},100,100,true));
            assert(!stop.ownerTryPermit(box));
            assert(!stop.workerMayFinish(pump));
            assert(!stop.workerPublishQuiescent(pump));
            if(!late)assert(stop.ownerRequestStop());
            Queue<Reply>::failures=failures;
            unsigned processed=0; Reply out{};
            Queue<Reply>::afterSend=[&]{
                if(late&&stop.ownerMayDispatch())assert(stop.ownerRequestStop());
                assert(!stop.ownerMayDispatch());
                assert(!stop.ownerRequestStop());
                assert(box.poll(99,out)==Box::Poll::retry_clock);
                assert(!stop.ownerTryPermit(box));
                assert(box.poll(101,out)==Box::Poll::timely);
                assert(out.ticket.seq==1);
                assert(stop.ownerTryPermit(box));
                assert(!stop.ownerWorkerQuiescent());
                assert(pump.pending()); // send epilogue not finished
                assert(!stop.workerMayFinish(pump));
                assert(!stop.workerPublishQuiescent(pump));
            };
            auto process=[&](const Request& req){++processed;return Reply{req.ticket};};
            for(unsigned i=0;i<=failures;++i){
                if(i<failures){
                    pump.step(box,process);
                    assert(pump.pending());
                    if(late&&stop.ownerMayDispatch())assert(stop.ownerRequestStop());
                    assert(!stop.ownerTryPermit(box));
                    assert(!stop.workerMayFinish(pump));
                    assert(!stop.ownerWorkerQuiescent());
                }else{
                    pump.step(box,process);
                    assert(stop.workerMayFinish(pump));
                }
                ++attempts;
            }
            Queue<Reply>::afterSend={};
            assert(processed==1&&!pump.pending());
            assert(stop.workerPublishQuiescent(pump));
            assert(stop.ownerWorkerQuiescent()&&!stop.ownerMayDispatch());
            assert(!stop.ownerRequestStop()&&!stop.ownerTryPermit(box));
            ++scenarios;
        }
    }
    // No outstanding request and a separate release/acquire visibility check.
    for(unsigned i=0;i<1000;++i){
        Box box; Pump pump; CloneStopDrain stop;
        int fromOwner=0,fromWorker=0;
        std::thread worker([&]{
            while(!stop.workerMayFinish(pump))std::this_thread::yield();
            assert(fromOwner==42);fromWorker=43;
            assert(stop.workerPublishQuiescent(pump));
        });
        fromOwner=42;
        assert(stop.ownerRequestStop()&&stop.ownerTryPermit(box));
        while(!stop.ownerWorkerQuiescent())std::this_thread::yield();
        assert(fromWorker==43);
        worker.join(); // required independently of quiescent flag
    }
    std::printf("PASS mailbox_cases=%u attempts=%u threaded=1000 sizeof=%zu\n",
        scenarios,attempts,sizeof(CloneStopDrain));
}
