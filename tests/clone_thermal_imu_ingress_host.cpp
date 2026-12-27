#include "clone_thermal_imu_ingress.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
int main(){
    using S=ThermalHistoryStatus;using A=ThermalImuAccept;
    unsigned cases=0,intervals=0,firstGaps=0,tailGaps=0;
    for(uint64_t dt: {5000ULL,2500ULL,1000ULL})for(unsigned mask=0;mask<256;++mask){
        CloneThermalGyroHistory h;CloneThermalImuIngress in;
        const uint64_t t=100000,end=t+dt;
        ThermalBiasSample old={t,{.01f,0,0}},next={t,{.02f,0,0}};
        float residual[3]={.03f,0,0};
        assert(h.reset(1)&&in.adopt(h,1));
        assert(h.push(1,t,.2f,0,0,old)&&h.push(1,end,.2f,0,0,old));
        assert(h.rebaseAtLatest(1,2,end,1000000,next,residual,1e-6f));
        assert(!in.adopt(h,3)&&in.adopt(h,2)&&!in.adopt(h,2));
        uint64_t prev=0;
        for(uint64_t k=1;k<=8;++k){
            if(mask&(1u<<(k-1)))continue;
            CloneThermalImuRecord v={2,k,end+k*dt,next,{.2f,0,0},false};
            bool gap=true;
            auto wrong=v;wrong.epoch=1;assert(in.accept(h,wrong,gap)==A::epoch&&!gap);
            wrong=v;wrong.thermal.observed=v.stamp+1;
            assert(in.accept(h,wrong,gap)==A::sample&&!gap);
            assert(in.accept(h,v,gap)==A::ok&&gap==(k-prev!=1));
            if(!prev&&gap)++firstGaps;
            unsigned calls=0;
            auto step=[&](uint64_t,uint64_t,const float (&w)[3]){
                ++calls;assert(std::fabs(w[0]-.18f)<1e-6f);return true;};
            const auto r=h.advance(2,end+prev*dt,v.stamp,20000,1000000,true,step);
            assert(r.status==(gap?S::gap:S::ok)&&calls==(gap?0u:1u));
            assert(in.accept(h,v,gap)==A::sequence&&!gap);
            ++intervals;prev=k;
        }
        assert(in.tailComplete(2,8)==(prev==8));
        assert(!in.tailComplete(1,prev)&&in.tailComplete(2,prev));
        if(prev!=8)++tailGaps;
        ++cases;
    }
    // Missing/held temperature is not an IMU discontinuity; strict replay
    // rejects stale temperature while permissive replay returns its quality.
    CloneThermalGyroHistory h;CloneThermalImuIngress in;bool gap=false;
    assert(h.reset(1)&&in.adopt(h,1));
    CloneThermalImuRecord a={1,1,1000,{0,{0,0,0}},{.2f,0,0},false};
    auto b=a;b.seq=2;b.stamp=6000;
    assert(in.accept(h,a,gap)==A::ok&&!gap&&in.accept(h,b,gap)==A::ok&&!gap);
    unsigned calls=0;auto step=[&](uint64_t,uint64_t,const float (&)[3]){++calls;return true;};
    assert(h.advance(1,1000,6000,6000,1000,true,step).status==S::temperature&&calls==0);
    assert(h.advance(1,1000,6000,6000,1000,false,step).quality==ThermalQuality::missing&&calls==1);
    auto c=b;c.seq=3;c.stamp=11000;c.thermal={10000,{.01f,0,0}};
    assert(in.accept(h,c,gap)==A::ok&&!gap);
    auto d=c;d.seq=4;d.stamp=16000;assert(in.accept(h,d,gap)==A::ok&&!gap);
    assert(h.advance(1,11000,16000,6000,1000,false,step).quality==ThermalQuality::stale);
    auto e=d;e.seq=5;e.stamp=21000;e.broken=true;assert(in.accept(h,e,gap)==A::ok&&gap);
    assert(h.advance(1,16000,21000,6000,1000,false,step).status==S::gap);
    std::printf("cases=%u intervals=%u first_gaps=%u tail_gaps=%u record=%zu ingress=%zu history=%zu\n",cases,intervals,firstGaps,tailGaps,sizeof(CloneThermalImuRecord),sizeof(CloneThermalImuIngress),sizeof(CloneThermalGyroHistory));
}
