#include "clone_thermal_gyro_history.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace ase;
using S=ThermalHistoryStatus;
static bool same(const ThermalEndpointRate& a,const ThermalEndpointRate& b){
    return a.epoch==b.epoch&&a.sampleUs==b.sampleUs&&a.observedUs==b.observedUs&&
        a.rate[0]==b.rate[0]&&a.rate[1]==b.rate[1]&&a.rate[2]==b.rate[2];
}
int main(){
    unsigned cases=0,accepted=0;
    const ThermalEndpointRate sentinel={99,98,97,{96,95,94}};
    for(unsigned count:{1u,2u,16u,17u,33u})
    for(bool broken:{false,true})
    for(bool missing:{false,true})
    for(unsigned mode=0;mode<8;++mode)
    for(unsigned age:{0u,100u,101u}){
        CloneThermalGyroHistory h;assert(h.reset(1));
        const uint64_t t=1000+count*2500;
        for(unsigned i=1;i<=count;++i){
            const uint64_t stamp=1000+i*2500;
            const ThermalBiasSample b=missing?ThermalBiasSample{0,{0,0,0}}:
                ThermalBiasSample{stamp,{1,2,3}};
            assert(h.push(1,stamp,5,8,11,b,broken&&i==count));
        }
        uint64_t epoch=1,stamp=t,now=t+age,maxAge=100;
        float r[3]={.5f,1.f,1.5f};
        if(mode==1)epoch=2;
        if(mode==2)stamp=t-1;
        if(mode==3)stamp=t+1;
        if(mode==4)now=t-1;
        if(mode==5)maxAge=0;
        if(mode==6)r[1]=std::numeric_limits<float>::infinity();
        if(mode==7)r[2]=std::numeric_limits<float>::quiet_NaN();
        S expected=S::ok;
        if(epoch!=1)expected=S::epoch;
        else if(now<stamp||!maxAge)expected=S::time;
        else if(stamp<t)expected=S::stale;
        else if(stamp>t)expected=S::wait;
        else if(broken)expected=S::gap;
        else if(missing||age>100)expected=S::temperature;
        else if(mode>=6)expected=S::sample;
        auto out=sentinel;
        assert(h.endpointRate(epoch,stamp,now,maxAge,r,out)==expected);
        if(expected==S::ok){
            ++accepted;assert(out.epoch==1&&out.sampleUs==t&&out.observedUs==t);
            assert(out.rate[0]==3.5f&&out.rate[1]==5.f&&out.rate[2]==6.5f);
        }else assert(same(out,sentinel));
        ++cases;
    }
    CloneThermalGyroHistory h;assert(h.reset(1));
    float r[3]={.5f,1,1.5f};auto out=sentinel;
    assert(h.endpointRate(1,1000,1000,100,r,out)==S::count&&same(out,sentinel));
    assert(h.push(1,1000,4,5,6,{1000,{1,1,1}}));
    assert(h.push(1,3500,8,9,10,{3500,{3,3,3}}));
    unsigned calls=0;
    auto res=h.advance(1,1000,3500,2500,10000,true,[&](uint64_t,uint64_t,const float (&w)[3]){
        ++calls;assert(w[0]==5&&w[1]==6&&w[2]==7);return true;
    });
    assert(res.status==S::ok&&calls==1);
    assert(h.endpointRate(1,3500,3500,100,r,out)==S::ok);
    assert(out.rate[0]==4.5f&&out.rate[1]==5&&out.rate[2]==5.5f);
    const auto before=out;
    res=h.advance(1,3500,3500,2500,100,true,[&](uint64_t,uint64_t,const float (&)[3]){++calls;return true;});
    assert(res.status==S::ok&&res.quality==ThermalQuality::none&&calls==1);
    assert(h.rebaseAtLatest(1,2,3500,100,{3500,{2,2,2}},r,0));
    assert(h.endpointRate(1,3500,3500,100,r,out)==S::epoch&&same(out,before));
    assert(h.endpointRate(2,3500,3500,100,r,out)==S::ok);
    assert(out.epoch==2&&out.rate[0]==before.rate[0]&&out.rate[1]==before.rate[1]&&out.rate[2]==before.rate[2]);
    uint64_t latest=0;assert(h.latestTime(2,latest)==S::count);
    assert(h.push(2,6000,9,10,11,{6000,{2,2,2}},true));
    const auto kept=out;assert(h.endpointRate(2,6000,6000,100,r,out)==S::gap&&same(out,kept));
    std::printf("cases=%u accepted=%u rejected=%u sizeof_endpoint=%zu sizeof_history=%zu\n",cases,accepted,cases-accepted,sizeof(ThermalEndpointRate),sizeof(CloneThermalGyroHistory));
}
