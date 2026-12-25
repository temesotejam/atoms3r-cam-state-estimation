#include "clone_wake_deadline.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main(){
    using namespace ase;
    unsigned cases=0;
    for(uint32_t hz:{100u,128u,250u,333u,1000u,1000000u}){
        for(uint32_t cap:{1u,2u,5u,100u}){
            for(uint64_t rem=0;rem<=20000;rem+=7){
                const auto p=cloneWakeWaitPlan(123456,123456+rem,hz,cap);
                uint32_t ref=0;
                while(ref<cap&&uint64_t(ref)*1000000u<rem*hz)++ref;
                assert(p.valid&&p.ticks==ref);
                assert(!rem||p.ticks>0);++cases;
            }
        }
    }
    for(uint64_t now:{uint64_t(0),uint64_t(1),UINT64_MAX-2,UINT64_MAX-1}){
        for(uint32_t hz:{1u,1000u,1000000u}){
            auto p=cloneWakeWaitPlan(now,cloneNoWakeDeadline,hz,UINT32_MAX-1);
            assert(p.valid&&p.ticks==UINT32_MAX-1);++cases;
        }
    }
    assert(cloneWakeWaitPlan(0,UINT64_MAX-1,1000000,UINT32_MAX-1).ticks==UINT32_MAX-1);
    assert(cloneWakeWaitPlan(UINT64_MAX-2,UINT64_MAX-1,1000,10).ticks==1);
    assert(cloneWakeWaitPlan(100,99,1000,10).ticks==0);
    assert(!cloneWakeWaitPlan(0,1,0,10).valid);
    assert(!cloneWakeWaitPlan(0,1,1000001,10).valid);
    assert(!cloneWakeWaitPlan(0,1,1000,0).valid);
    assert(!cloneWakeWaitPlan(0,1,1000,UINT32_MAX).valid);
    assert(cloneFirstExpiredUs(100000,50000)==150001);
    assert(cloneFirstExpiredUs(UINT64_MAX-10,9)==cloneNoWakeDeadline);
    assert(cloneFirstExpiredUs(UINT64_MAX-10,10)==cloneNoWakeDeadline);
    assert(cloneFirstExpiredUs(UINT64_MAX-10,8)==UINT64_MAX-1);
    cases+=11;
    CloneWakeDeadlines d;
    assert(d.earliest()==cloneNoWakeDeadline);
    d.imu=20;d.horizon=19;d.expire=18;d.retry=17;
    assert(d.earliest()==17);d.retry=cloneNoWakeDeadline;
    assert(d.earliest()==18);d.expire=cloneNoWakeDeadline;
    assert(d.earliest()==19);d.horizon=cloneNoWakeDeadline;
    assert(d.earliest()==20);cases+=5;
    // Ideal tick phase model at 1 kHz. At most one tick of late release,
    // without scheduler latency. An early timeout requires another plan.
    unsigned early=0,exact=0,late=0;
    int64_t minError=0,maxError=0;
    for(uint64_t rem=1;rem<=5000;++rem){
        const auto p=cloneWakeWaitPlan(0,rem,1000,10);
        for(uint64_t phase=0;phase<1000;++phase){
            const int64_t error=int64_t(uint64_t(p.ticks)*1000-phase)-int64_t(rem);
            assert(error>=-999&&error<=999);
            if(error<minError)minError=error;
            if(error>maxError)maxError=error;
            if(error<0)++early;else if(error>0)++late;else ++exact;
        }
    }
    std::printf("clone_wake_deadline_host PASS %u cases; phase model early=%u exact=%u late=%u error=[%lld,%lld] us\n",cases,early,exact,late,(long long)minError,(long long)maxError);
}
