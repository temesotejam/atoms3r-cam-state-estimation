#include "clone_thermal_gyro_history.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>
using namespace ase;
using S=ThermalHistoryStatus;
using Q=ThermalQuality;
int main(){
    unsigned total=0,ok=0,rejected=0,strictReject=0,steps=0;
    for(uint64_t base:{100ull,1ull<<55})
    for(unsigned size:{0u,1u,2u,16u,20u})
    for(unsigned broken:{0u,1u,8u,19u})
    for(unsigned firstRead:{0u,2u,21u}){
        CloneThermalGyroHistory h; assert(h.reset(1));
        auto observed=[&](unsigned i)->uint64_t{return i<firstRead?0:base+(firstRead+((i-firstRead)/4)*4)*5000;};
        for(unsigned i=0;i<size;++i){
            uint64_t o=observed(i); assert(h.push(1,base+i*5000,1,2,3,{o,{o?0.25f:0.f,0,0}},broken&&i==broken));
        }
        for(uint64_t epoch:{1ull,2ull})
        for(unsigned a=0;a<=42;++a) for(unsigned b=0;b<=42;++b)
        for(uint64_t gap:{0ull,4999ull,5000ull,20001ull})
        for(uint64_t age:{0ull,2500ull,5000ull,20000ull})
        for(bool strict:{false,true}){
            const uint64_t start=a?base+(a-1)*2500:0,end=b?base+(b-1)*2500:0;
            const unsigned first=size>16?size-16:0;
            S expected=S::ok; Q quality=Q::none; unsigned count=0;
            if(epoch!=1)expected=S::epoch;
            else if(!start||end<start||!gap||gap>20000||!age)expected=S::time;
            else if(size<2)expected=S::count;
            else if(start<base+first*5000)expected=S::stale;
            else if(end>base+(size-1)*5000)expected=S::wait;
            else if(start<end){
                for(unsigned i=first+1;i<size;++i){
                    const uint64_t l=base+(i-1)*5000,r=base+i*5000;
                    if(start<r&&end>l){
                        if(i==broken||gap<5000){expected=S::gap;quality=Q::none;break;}
                        const uint64_t hi=end<r?end:r,o=observed(i-1);
                        const Q q=!o?Q::missing:(hi-o<=age?Q::fresh:Q::stale);
                        if(int(q)>int(quality))quality=q;
                        ++count;
                    }
                }
                if(expected==S::ok&&strict&&(quality==Q::missing||quality==Q::stale))expected=S::temperature;
            }
            const auto p=h.preflight(epoch,start,end,gap,age,strict);
            unsigned n=0; uint64_t covered=0;
            auto r=h.advance(epoch,start,end,gap,age,strict,[&](uint64_t lo,uint64_t hi,const float (&w)[3]){
                assert(hi>lo&&lo==start+covered);
                const unsigned i=unsigned((lo-base)/5000);
                assert(std::abs(w[0]-(observed(i)?0.75f:1.f))<1e-6f);
                ++n;covered+=hi-lo;return true;
            });
            assert(p.status==expected&&r.status==expected&&p.quality==quality&&r.quality==quality);
            if(expected==S::ok){assert(p.intervals==count&&n==count&&covered==end-start&&r.reached==end);++ok;steps+=n;}
            else {assert(!p.intervals&&!n&&r.reached==start);++rejected;if(expected==S::temperature)++strictReject;}
            ++total;
        }
    }
    CloneThermalGyroHistory h; assert(h.reset(1));
    for(unsigned i=0;i<16;++i)assert(h.push(1,100+i*5000,1,0,0,{100,{0,0,0}}));
    assert(h.preflight(1,100,75100,5000,80000,true).intervals==15);
    assert(h.push(1,80100,1,0,0,{100,{0,0,0}}));
    unsigned n=0;
    auto apply=[&](uint64_t,uint64_t,const float (&)[3]){return ++n!=3;};
    auto r=h.advance(1,100,75100,5000,80000,true,apply); assert(r.status==S::stale&&!n);
    r=h.advance(1,5100,80100,5000,10000,false,apply);
    assert(r.status==S::apply_failed&&r.reached==15100&&r.quality==Q::stale&&n==3);
    assert(h.reset(2));assert(h.preflight(1,5100,80100,5000,10000,false).status==S::epoch);
    // All stored scalars finite; bias subtraction overflows. Numerical error
    // must beat strict temperature rejection and suppress every callback.
    const float f=std::numeric_limits<float>::max();
    assert(h.push(2,100,0,0,0,{0,{0,0,0}}));
    assert(h.push(2,5100,f,0,0,{5100,{-f,0,0}}));
    assert(h.push(2,10100,f,0,0,{5100,{-f,0,0}}));
    const auto p=h.preflight(2,100,10100,5000,1,true);
    n=0;r=h.advance(2,100,10100,5000,1,true,apply);
    assert(p.status==S::sample&&p.quality==Q::none&&!p.intervals&&r.status==S::sample&&r.quality==Q::none&&!n&&r.reached==100);
    std::printf("cases=%u ok=%u rejected=%u strictReject=%u steps=%u history=%zu result=%zu\n",total,ok,rejected,strictReject,steps,sizeof(CloneThermalGyroHistory),sizeof(ThermalHistoryPreflight));
}
