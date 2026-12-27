#include "clone_thermal_gyro_history.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace ase;
using S=ThermalHistoryStatus;
using Q=ThermalQuality;
static uint32_t seed=0x157cafe;
static uint32_t rnd(){seed=seed*1664525u+1013904223u;return seed;}
int main(){
    const uint64_t base=uint64_t(1)<<55;
    double worst=0;
    for(unsigned k=0;k<5000;++k){
        CloneThermalGyroHistory h;assert(h.reset(1));
        const uint64_t dt=1000+rnd()%4001;
        const unsigned jump=9+rnd()%14;
        const float step=float(int(rnd()%2001)-1000)*.001f;
        for(unsigned i=0;i<24;++i){
            const uint64_t t=base+i*dt;
            const ThermalBiasSample b={i<jump?base:base+jump*dt,{i<jump?0.f:step,0,0}};
            assert(h.push(1,t,float(i)*.125f,2,-3,b));
        }
        const uint64_t lo=base+8*dt+rnd()%(14*dt),hi=lo+1+rnd()%(base+23*dt-lo);
        double v=0;unsigned calls=0;uint64_t reached=lo;
        auto apply=[&](uint64_t a,uint64_t b,const float (&w)[3]){
            assert(a==reached&&b>a&&std::fabs(w[1]-2)<1e-6f&&std::fabs(w[2]+3)<1e-6f);reached=b;++calls;
            v+=double(w[0])*double(b-a)*1e-6;return true;
        };
        const auto res=h.advance(1,lo,hi,7500,1000000,true,apply);
        assert(res.status==S::ok&&res.quality==Q::fresh&&res.reached==hi&&calls<=15);
        const double u=double(lo-base)/dt,z=double(hi-base)/dt;
        const uint64_t j=base+jump*dt,after=hi>j?hi-(lo>j?lo:j):0;
        const double truth=.0625*(z*z-u*u)*dt*1e-6-double(step)*after*1e-6;
        const double err=std::fabs(v-truth);if(err>worst)worst=err;assert(err<2e-7);
    }
    CloneThermalGyroHistory h;assert(h.reset(1));
    unsigned calls=0;auto apply=[&](uint64_t,uint64_t,const float (&)[3]){++calls;return true;};
    const ThermalBiasSample missing={0,{0,0,0}},known={base,{.1f,0,0}};
    assert(h.push(1,base,1,2,3,known));
    assert(!h.push(1,base+1,1,2,3,missing));
    assert(!h.push(1,base+1,1,2,3,{base,{.2f,0,0}}));
    assert(!h.push(1,base+1,1,2,3,{base+2,{0,0,0}}));
    assert(!h.push(1,base+1,1,2,3,{base+1,{std::numeric_limits<float>::infinity(),0,0}}));
    assert(h.push(1,base+5000,1,2,3,known));
    assert(h.push(1,base+10000,1,2,3,{base+10000,{.2f,0,0}}));
    for(unsigned offset=1;offset<=10000;++offset){
        calls=0;auto r=h.advance(1,base,base+offset,7500,5000,true,apply);
        assert(r.quality==(offset<=5000?Q::fresh:Q::stale));
        assert(r.status==(offset<=5000?S::ok:S::temperature));
        assert(calls==(offset<=5000?1u:0u));
        calls=0;r=h.advance(1,base,base+offset,7500,5000,false,apply);
        assert(r.status==S::ok&&calls==(offset<=5000?1u:2u));
    }
    calls=0;auto r=h.advance(1,base+10000,base+10000,7500,5000,true,apply);
    assert(r.status==S::ok&&r.quality==Q::none&&calls==0);
    assert(h.push(1,base+15000,1,2,3,{base+10000,{.2f,0,0}},true));
    r=h.advance(1,base,base+15000,7500,5000,false,apply);
    assert(r.status==S::gap&&r.reached==base&&calls==0);
    assert(h.reset(2)&&!h.reset(1));
    assert(h.push(2,base,1,2,3,missing)&&h.push(2,base+5000,1,2,3,known));
    r=h.advance(2,base,base+5000,7500,5000,true,apply);
    assert(r.status==S::temperature&&r.quality==Q::missing&&calls==0);
    r=h.advance(2,base,base+5000,7500,5000,false,apply);
    assert(r.status==S::ok&&r.quality==Q::missing&&calls==1);
    assert(h.reset(3));
    for(unsigned i=0;i<16;++i)assert(h.push(3,base+i*5000,1,2,3,known));
    for(unsigned fail=1;fail<=15;++fail){
        calls=0;auto stop=[&](uint64_t,uint64_t,const float (&)[3]){return ++calls!=fail;};
        r=h.advance(3,base,base+75000,7500,100000,true,stop);
        assert(r.status==S::apply_failed&&r.reached==base+(fail-1)*5000&&calls==fail);
    }
    std::printf("5000 integral cases, 20000 freshness cases, 15 failure positions, max error %.9g rad, sizeof %zu B\n",worst,sizeof(CloneThermalGyroHistory));
}
