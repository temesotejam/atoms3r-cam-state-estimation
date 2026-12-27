#include "clone_thermal_stop_fifo.hpp"
#include "clone_thermal_imu_ingress.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <mutex>
using namespace ase;
using S=ThermalHistoryStatus;
using A=ThermalImuAccept;
using C=ThermalStopCheck;
using Fifo=CloneThermalStopFifo<CloneThermalImuRecord,4,std::mutex>;
int main(){
    unsigned cases=0,ready=0,tail=0,readyWithGap=0,dropped=0,invalid=0,intervals=0;
    for(uint64_t dt:{5000ULL,2500ULL,1000ULL})
    for(unsigned cadence:{1u,3u,8u})
    for(unsigned mask=0;mask<256;++mask)
    for(bool malformed:{false,true}){
        CloneThermalGyroHistory h; CloneThermalImuIngress in; Fifo q;
        CloneThermalStopFence f;
        const uint64_t t=100000,boundary=t+dt;
        ThermalBiasSample old={t,{.01f,0,0}},next={t,{.02f,0,0}};
        float residual[3]={.03f,0,0};
        assert(h.reset(1)&&in.adopt(h,1));
        assert(h.push(1,t,.2f,0,0,old)&&h.push(1,boundary,.2f,0,0,old));
        assert(h.rebaseAtLatest(1,2,boundary,1000000,next,residual,1e-6f));
        assert(in.adopt(h,2)&&f.request(2,1));
        uint64_t lastSeq=0,lastStamp=0; bool anyGap=false;
        auto drain=[&](){
            CloneThermalImuRecord v{};
            while(q.receive(v)){
                bool gap=false;
                auto a=in.accept(h,v,gap);
                if(malformed&&v.seq==4){assert(a==A::sample&&!gap);++invalid;continue;}
                assert(a==A::ok&&gap==(v.seq!=lastSeq+1));
                unsigned calls=0;
                auto step=[&](uint64_t,uint64_t,const float (&w)[3]){
                    ++calls;assert(std::fabs(w[0]-.18f)<1e-6f);return true;};
                auto r=h.advance(2,lastSeq?lastStamp:boundary,v.stamp,20000,1000000,true,step);
                assert(r.status==(gap?S::gap:S::ok)&&calls==(gap?0u:1u));
                anyGap=anyGap||gap;lastSeq=v.seq;lastStamp=v.stamp;++intervals;
            }
        };
        for(uint64_t k=1;k<=8;++k){
            CloneThermalImuRecord v={2,k,boundary+k*dt,next,{.2f,0,0},false};
            if(malformed&&k==4)v.thermal.observed=v.stamp+1;
            if(!(mask&(1u<<(k-1)))&&!q.send(v))++dropped;
            if(k%cadence==0&&k!=8)drain();
        }
        const ThermalStopAck ack={2,1,8,boundary+8*dt};
        assert(f.check({2,2,8,ack.finalAttemptStamp},q,in,lastStamp)==C::mismatch);
        if(!q.empty())assert(f.check(ack,q,in,lastStamp)==C::waiting);
        drain();assert(q.empty());
        const auto result=f.check(ack,q,in,lastStamp);
        assert(result==(lastSeq==8?C::ready:C::tail_missing));
        if(result==C::ready){++ready;if(anyGap)++readyWithGap;
            assert(f.check(ack,q,in,lastStamp-1)==C::tail_missing);
        }else ++tail;
        assert(f.finish(1)&&!f.request(2,1));++cases;
    }
    // A stop can be complete and rebase succeed, but the acquisition pause
    // is NOT an observed interval. Compare an explicit broken restart.
    unsigned unsafe=0,safe=0;
    for(uint64_t dt:{5000ULL,2500ULL,1000ULL})for(unsigned pause=1;pause<=20;++pause)
    for(bool broken:{false,true}){
        CloneThermalGyroHistory h;CloneThermalImuIngress in;
        const uint64_t t=100000,b=t+dt;
        ThermalBiasSample old={t,{.01f,0,0}},next={t,{.02f,0,0}};
        float residual[3]={.03f,0,0};bool gap=false;
        assert(h.reset(1)&&h.push(1,t,.2f,0,0,old)&&h.push(1,b,.2f,0,0,old));
        assert(h.rebaseAtLatest(1,2,b,1000000,next,residual,1e-6f)&&in.adopt(h,2));
        const uint64_t stamp=b+dt+1000*pause;
        CloneThermalImuRecord v={2,1,stamp,next,{.2f,0,0},broken};
        assert(in.accept(h,v,gap)==A::ok&&gap==broken);
        unsigned calls=0;auto step=[&](uint64_t,uint64_t,const float (&)[3]){++calls;return true;};
        auto r=h.advance(2,b,stamp,20000,1000000,true,step);
        const bool accepted=!broken&&stamp-b<=20000;
        assert(r.status==(accepted?S::ok:S::gap)&&calls==(accepted?1u:0u));
        if(accepted)++unsafe;
        if(broken&&r.status==S::gap)++safe;
        // Next contiguous interval is locally valid; this does not repair the old pose.
        v.seq=2;v.stamp+=dt;v.broken=false;
        assert(in.accept(h,v,gap)==A::ok&&!gap);
        assert(h.advance(2,stamp,v.stamp,20000,1000000,true,step).status==S::ok);
    }
    std::printf("cases=%u ready=%u tail=%u readyWithGap=%u dropped=%u invalid=%u intervals=%u pause_accepted=%u pause_broken_rejected=%u record=%zu fifo4=%zu fifo16=%zu\n",cases,ready,tail,readyWithGap,dropped,invalid,intervals,unsafe,safe,sizeof(CloneThermalImuRecord),sizeof(Fifo),sizeof(CloneThermalStopFifo<CloneThermalImuRecord,16,std::mutex>));
}
