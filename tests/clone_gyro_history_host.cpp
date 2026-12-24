#include "clone_gyro_history.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace ase;
using S=GyroHistoryStatus;
static uint32_t seed=0x104cafe;
static uint32_t rnd(){seed=seed*1664525u+1013904223u;return seed;}
int main(){
    const uint64_t base=uint64_t(1)<<55;
    double worst=0;unsigned maxCalls=0;
    for(unsigned k=0;k<5000;++k){
        CloneGyroHistory h;assert(h.reset(1));
        uint64_t t=base;double a[3],b[3];
        for(unsigned j=0;j<3;++j){a[j]=(int(rnd()%12001)-6000)*.001;b[j]=(int(rnd()%80001)-40000)*.001;}
        // Overwrite 8 entries; the oldest retained sample is the ninth.
        uint64_t oldest=0;
        for(unsigned i=0;i<24;++i){
            if(i)t+=4000+rnd()%2001;
            if(i==8)oldest=t;
            const double u=(t-base)*1e-6;
            assert(h.push(1,t,float(a[0]+b[0]*u),float(a[1]+b[1]*u),float(a[2]+b[2]*u)));
        }
        const uint64_t lo=oldest+rnd()%25000,hi=lo+1+rnd()%(t-lo);
        double v[3]={};unsigned calls=0;uint64_t reached=lo;
        auto apply=[&](uint64_t l,uint64_t r,const float (&w)[3]){
            assert(l==reached&&r>l);reached=r;++calls;
            for(unsigned j=0;j<3;++j)v[j]+=double(w[j])*(r-l)*1e-6;
            return true;
        };
        const auto res=h.advance(1,lo,hi,7500,apply);
        assert(res.status==S::ok&&res.reached==hi&&reached==hi&&calls<=15);
        if(calls>maxCalls)maxCalls=calls;
        const double u=(lo-base)*1e-6,z=(hi-base)*1e-6;
        for(unsigned j=0;j<3;++j){
            const double e=std::fabs(v[j]-(a[j]*(z-u)+.5*b[j]*(z*z-u*u)));
            if(e>worst)worst=e;
            assert(e<2e-7);
        }
    }
    CloneGyroHistory h;unsigned calls=0;
    auto count=[&](uint64_t,uint64_t,const float (&)[3]){++calls;return true;};
    auto reject=[&](uint64_t ep,uint64_t l,uint64_t r,uint64_t gap,S status){
        calls=0;const auto res=h.advance(ep,l,r,gap,count);
        assert(res.status==status&&res.reached==l&&calls==0);
    };
    assert(!h.reset(0)&&h.reset(7)&&!h.reset(7)&&!h.reset(6));
    reject(7,base,base,7500,S::count);
    assert(h.push(7,base,1,2,3));
    assert(!h.push(7,base,1,2,3)&&!h.push(6,base+1,1,2,3));
    assert(!h.push(7,base+1,std::numeric_limits<float>::infinity(),0,0));
    assert(h.push(7,base+5000,1,2,3));
    assert(h.push(7,base+10000,1,2,3,true)); // loss invisible to timestamp-only gate
    assert(h.push(7,base+15000,1,2,3));
    assert(h.push(7,base+25000,1,2,3));
    reject(8,base,base+5000,7500,S::epoch);
    reject(7,base-1,base,7500,S::stale);
    reject(7,base,base+25001,7500,S::wait);
    reject(7,base+1,base,7500,S::time);
    reject(7,base,base+1,20001,S::time);
    reject(7,base,base+15000,7500,S::gap);
    reject(7,base+10000,base+25000,7500,S::gap);
    calls=0;assert(h.advance(7,base+10000,base+15000,7500,count).status==S::ok&&calls==1);
    calls=0;assert(h.advance(7,base+25000,base+25000,7500,count).status==S::ok&&calls==0);
    assert(h.reset(8));
    for(unsigned i=0;i<16;++i)assert(h.push(8,base+i*5000,1,2,3));
    calls=0;assert(h.advance(8,base,base+75000,7500,count).status==S::ok&&calls==15);
    for(unsigned fail=1;fail<=15;++fail){
        calls=0;auto apply=[&](uint64_t,uint64_t,const float (&)[3]){return ++calls!=fail;};
        const auto res=h.advance(8,base,base+75000,7500,apply);
        assert(res.status==S::apply_failed&&calls==fail&&res.reached==base+(fail-1)*5000);
    }
    std::printf("5000 linear cases, 15 failure positions, max segments %u, max integral error %.9g rad, sizeof history %zu B\n",maxCalls,worst,sizeof(CloneGyroHistory));
}
