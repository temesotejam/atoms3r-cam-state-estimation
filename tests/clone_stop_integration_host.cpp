#include "clone_stop_integration.hpp"
#include "clone_publisher_guard.hpp"
#include "clone_worker_pump.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <functional>
using namespace ase;
template<class T> struct Queue {
    static unsigned failures;
    static bool failPop;
    static std::function<void()> afterSend;
    bool full=false;T item{};
    bool init(){return true;}
    bool send(const T& x){
        if(failures){--failures;return false;}
        if(full)return false;
        item=x;full=true;if(afterSend)afterSend();return true;
    }
    bool peek(T& x){if(!full)return false;x=item;return true;}
    bool receive(T& x){if(failPop||!peek(x))return false;full=false;return true;}
};
template<class T> unsigned Queue<T>::failures=0;
template<class T> bool Queue<T>::failPop=false;
template<class T> std::function<void()> Queue<T>::afterSend;
using Tx=CloneOwnerTransaction<Queue>;
using Guard=ClonePublisherGuard<int,std::mutex>;
using Stop=CloneStopIntegration<Guard,Tx>;
using Pump=CloneWorkerPump<CloneVisualSnapshot,CloneOwnerReply>;
using E=OwnerVisualEvent;
int main(){
    unsigned cases=0,released=0,quarantined=0,attempts=0;
    // Seed in flight or initially idle; stop inside an admitted publisher or
    // outside; independent timeout, external sender and late integrity fault.
    for(unsigned flight=0;flight<2;++flight)
    for(unsigned pub=0;pub<2;++pub)
    for(unsigned late=0;late<2;++late)
    for(unsigned fault=0;fault<4;++fault)
    for(unsigned failures=0;failures<5;++failures){
        if(!flight&&(failures||fault==1))continue;
        Tx tx;Guard guard;int endpoint=7;Stop stop(guard,tx);Pump pump;
        CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
        CloneCovariance p{};for(unsigned i=0;i<6;++i)p.p[i][i]=.02f;
        CloneLifecycle clock;unsigned n=6;uint64_t rev=0;
        CloneUpdateScratch scratch{};CloneCorrection result{};ClonePairInnovationDiagnostic diag{};
        CloneVisualLinearization l{};for(unsigned i=0;i<3;++i)l.c[i][i]=l.d[i][i]=1;
        assert(tx.mailbox.init()&&tx.reset(1,m,p,n,clock)&&clock.advance(100000));
        assert(guard.attach(endpoint)&&stop.ownerMayDispatch());
        if(flight)assert(tx.dispatch(1,1,100000,105000,true,rev,1,l,m,p,n,clock));
        auto poll=[&](uint64_t wall){
            return stop.ownerPoll(wall,rev,1,m,p,n,clock,30.f,.5f,1.f,scratch,result,diag);
        };
        auto begin=[&]{
            assert(stop.ownerBegin(m,p,n,clock)&&!stop.ownerMayDispatch());
            assert(!stop.ownerBegin(m,p,n,clock)&&tx.visualStopped()&&n==6);
            assert(!stop.ownerConfirmOsRetired()&&!stop.ownerDetach());
            if(late)stop.ownerTimeout();
            assert(stop.ownerTimedOut()==bool(late));
            assert(!guard.withPublisher([](int&){}));
        };
        auto drain=[&]{
            if(flight){
                Queue<CloneOwnerReply>::failures=failures;
                Queue<CloneOwnerReply>::afterSend=[&]{
                    assert(pump.pending()&&!stop.workerDrain().workerMayFinish(pump));
                    if(fault==1){
                        Queue<CloneOwnerReply>::failPop=true;
                        assert(poll(110000)==E::fault);
                        Queue<CloneOwnerReply>::failPop=false;
                        assert(!stop.ownerTryPermit()&&poll(110001)==E::fault);
                    }else{
                        assert(poll(104999)==E::retry_clock);
                        assert(poll(110000)==E::drained&&rev==0);
                        assert(stop.ownerTryPermit());
                        assert(!stop.workerDrain().workerPublishQuiescent(pump));
                    }
                };
                unsigned processed=0;
                for(unsigned i=0;i<=failures;++i){
                    pump.step(tx.mailbox,[&](const CloneVisualSnapshot& req){
                        ++processed;CloneOwnerReply ack{};ack.ticket=req.ticket;return ack;
                    });++attempts;
                    if(i<failures)assert(pump.pending()&&!stop.ownerTryPermit());
                }
                Queue<CloneOwnerReply>::afterSend={};
                assert(processed==1&&!pump.pending());
            }else assert(stop.ownerTryPermit());
            if(fault!=1)assert(stop.workerDrain().workerPublishQuiescent(pump));
            else assert(!stop.workerDrain().workerPublishQuiescent(pump));
            assert(!stop.ownerConfirmPipelineFinished()); // external senders not retired
            if(fault!=1)assert(stop.ownerConfirmSendersStopped());
            else assert(!stop.ownerConfirmSendersStopped());
            if(pub)assert(!stop.ownerConfirmPipelineFinished()); // publisher still admitted
        };
        if(pub)assert(guard.withPublisher([&](int& e){assert(&e==&endpoint);begin();drain();}));
        else{begin();drain();}
        if(fault==2)stop.ownerIntegrityFault();
        if(fault==1||fault==2){
            assert(stop.ownerFaulted()&&!stop.ownerConfirmPipelineFinished());
            assert(!stop.ownerConfirmOsRetired()&&!stop.ownerDetach());
            assert(!guard.attach(endpoint));++quarantined;
        }else{
            assert(stop.ownerCanFinishPipeline()&&stop.ownerConfirmPipelineFinished());
            assert(!stop.ownerCanFinishPipeline()&&!stop.ownerDetach());
            assert(poll(120000)==E::none); // no access after owner retirement
            assert(stop.ownerConfirmOsRetired());
            if(fault==3){
                stop.ownerIntegrityFault();assert(!stop.ownerDetach());
                assert(!guard.attach(endpoint));++quarantined;
            }else{
                assert(stop.ownerDetach()==&endpoint&&stop.ownerDetached());
                assert(!stop.ownerDetach()&&!stop.ownerMayDispatch());
                assert(guard.attach(endpoint));guard.close();assert(guard.detach()==&endpoint);
                ++released;
            }
        }
        assert(clock.advance(105000)&&n==6&&rev==0);
        ++cases;
    }
    // Permanent ACK failure: timeout cannot authorize release; no forced reset.
    Tx tx;Guard guard;int endpoint=1;Stop stop(guard,tx);Pump pump;
    CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
    CloneCovariance p{};CloneLifecycle clock;unsigned n=6;
    CloneVisualLinearization l{};for(unsigned i=0;i<3;++i)l.c[i][i]=l.d[i][i]=1;
    assert(tx.mailbox.init()&&tx.reset(1,m,p,n,clock)&&clock.advance(100000));
    assert(guard.attach(endpoint)&&tx.dispatch(1,1,100000,105000,true,0,1,l,m,p,n,clock));
    assert(stop.ownerBegin(m,p,n,clock));stop.ownerTimeout();
    Queue<CloneOwnerReply>::failures=100;
    for(unsigned i=0;i<100;++i){
        pump.step(tx.mailbox,[](const CloneVisualSnapshot& req){CloneOwnerReply a{};a.ticket=req.ticket;return a;});
        assert(pump.pending()&&!stop.ownerTryPermit()&&!stop.ownerDetach());
    }
    assert(stop.ownerConfirmSendersStopped()&&!stop.ownerConfirmPipelineFinished());
    // Objects are local host fixtures with no concurrent actors, not a target
    // recovery procedure. Pending work is intentionally left unresolved.
    std::printf("PASS cases=%u released=%u quarantined=%u attempts=%u permanent_prefix=100 sizeof=%zu\n",
                cases,released,quarantined,attempts,sizeof(Stop));
}
