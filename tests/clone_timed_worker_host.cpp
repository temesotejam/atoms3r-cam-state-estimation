#include "clone_timed_worker.hpp"
#include <cassert>
#include <initializer_list>
#include <cstdio>
struct Req { unsigned id; };
struct Ack { unsigned id; };
struct Box {
    uint64_t& now; unsigned failures,sends=0; bool ready=true,delivered=false;
    Box(uint64_t& t,unsigned f):now(t),failures(f){}
    bool receive(Req& r){if(!ready)return false;ready=false;r={7};return true;}
    bool reply(const Ack& a){assert(a.id==7&&!delivered);++sends;now+=37;
        if(failures){--failures;return false;}delivered=true;return true;}
};
int main(){
    using namespace ase;using A=CloneTimedAction;
    unsigned cases=0,attempts=0,early=0;
    for(uint64_t interval:{500u,1000u,2000u,5000u})
    for(unsigned failures=0;failures<=100;++failures)
    for(unsigned late:{0u,1u,10000u})for(bool notifyOk:{false,true}){
        uint64_t now=100;Box box(now,failures);CloneWorkerPump<Req,Ack> pump;CloneAckRetry retry;
        unsigned processed=0,notifies=0;
        auto process=[&](Req r){++processed;now+=123;return Ack{r.id};};
        auto notify=[&](uint32_t b){assert(b==CloneWakeBits::ack&&box.delivered&&!pump.pending());++notifies;return notifyOk;};
        auto clock=[&](){return now;};
        auto step=[&](){return stepTimedCloneWorker(retry,pump,box,process,notify,clock,interval);};
        for(unsigned i=0;i<=failures;++i){
            const auto r=step();++attempts;
            assert(r.action==A::ran&&r.notified==(i==failures&&notifyOk));
            assert(processed==1&&box.sends==i+1&&notifies==unsigned(i==failures));
            if(i==failures)break;
            assert(pump.pending()&&retry.due==now+interval);
            for(uint64_t t:{now,retry.due-1}){
                now=t;auto w=cloneTimedWait(retry,true,now,1000,2);
                assert(w.valid&&!w.notification&&w.ticks>=1&&w.ticks<=2);
                assert(step().action==A::wait_retry&&box.sends==i+1);++early;
            }
            now=retry.due+late;
            auto w=cloneTimedWait(retry,true,now,1000,2);
            assert(w.valid&&!w.notification&&w.ticks==0);
        }
        assert(!pump.pending()&&retry.due==0&&box.delivered);
        auto w=cloneTimedWait(retry,false,now,1000,2);
        assert(w.valid&&w.notification&&w.ticks==2);
        assert(step().action==A::ran&&box.sends==failures+1);++cases;
    }
    CloneAckRetry r;
    assert(!r.schedule(10,9,1)&&r.due==UINT64_MAX);
    assert(!r.schedule(10,10,0)&&r.due==UINT64_MAX);
    assert(!r.schedule(UINT64_MAX-5,UINT64_MAX-5,5)&&r.due==UINT64_MAX);
    assert(r.schedule(UINT64_MAX-5,UINT64_MAX-5,4)&&r.due==UINT64_MAX-1);
    uint64_t now=10;Box box(now,1);CloneWorkerPump<Req,Ack> pump;CloneAckRetry retry;
    auto process=[](Req req){return Ack{req.id};};auto notify=[](uint32_t){return true;};auto clock=[&](){return now;};
    assert(stepTimedCloneWorker(retry,pump,box,process,notify,clock,0).action==A::fault&&box.sends==0);
    assert(stepTimedCloneWorker(retry,pump,box,process,notify,clock,UINT64_MAX).action==A::fault&&pump.pending());
    assert(stepTimedCloneWorker(retry,pump,box,process,notify,clock,500).action==A::fault&&box.sends==1);
    auto w=cloneTimedWait(retry,true,now,1000,2);assert(w.valid&&!w.notification&&w.ticks==2);
    assert(!cloneTimedWait(retry,true,now,1000,0).valid);
    std::printf("cases=%u attempts=%u early=%u retry sizeof=%zu\n",cases,attempts,early,sizeof(CloneAckRetry));
}
