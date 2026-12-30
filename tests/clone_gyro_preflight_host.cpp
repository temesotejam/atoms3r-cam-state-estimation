#include "clone_gyro_history.hpp"
#include <initializer_list>
#include <cassert>
#include <cstdio>
using namespace ase;
using S=GyroHistoryStatus;
int main(){
    unsigned total=0, ok=0, rejected=0, steps=0;
    for(uint64_t base: {100ull, (1ull<<55)})
    for(unsigned size: {0u,1u,2u,16u,20u})
    for(unsigned broken: {0u,1u,8u,19u}){
        CloneGyroHistory h; assert(h.reset(1));
        for(unsigned i=0;i<size;++i)
            assert(h.push(1,base+5000*i,1,2,3,broken==i&&broken!=0));
        for(uint64_t epoch: {1ull,2ull})
        for(unsigned a=0;a<=42;++a) for(unsigned b=0;b<=42;++b)
        for(uint64_t gap: {0ull,4999ull,5000ull,20001ull}){
            const uint64_t start=a?base+(a-1)*2500:0;
            const uint64_t end=b?base+(b-1)*2500:0;
            unsigned n=0; uint64_t covered=0;
            auto p=h.preflight(epoch,start,end,gap);
            auto r=h.advance(epoch,start,end,gap,[&](uint64_t lo,uint64_t hi,const float (&w)[3]){
                assert(hi>lo&&std::abs(w[0]-1.f)<1e-6f);++n;covered+=hi-lo;return true;
            });
            // Independent interval-overlap oracle, with range rejection priority.
            S expected=S::ok; unsigned count=0;
            const unsigned first=size>16?size-16:0;
            if(epoch!=1)expected=S::epoch;
            else if(!start||end<start||!gap||gap>20000)expected=S::time;
            else if(size<2)expected=S::count;
            else if(start<base+first*5000)expected=S::stale;
            else if(end>base+(size-1)*5000)expected=S::wait;
            else if(start<end){
                for(unsigned i=first+1;i<size;++i){
                    if(start<base+i*5000&&end>base+(i-1)*5000){
                        if(i==broken||gap<5000){expected=S::gap;break;}
                        ++count;
                    }
                }
            }
            assert(p.status==expected&&r.status==expected);
            if(expected==S::ok){assert(p.intervals==count&&n==count&&covered==end-start&&r.reached==end);++ok;steps+=n;}
            else {assert(p.intervals==0&&n==0&&r.reached==start);++rejected;}
            ++total;
        }
    }
    // Preflight is NOT a ticket: history may change before advance.
    CloneGyroHistory h; assert(h.reset(1));
    for(unsigned i=0;i<16;++i)assert(h.push(1,100+5000*i,1,0,0));
    assert(h.preflight(1,100,75100,5000).intervals==15);
    assert(h.push(1,80100,1,0,0));
    unsigned n=0;
    auto r=h.advance(1,100,75100,5000,[&](uint64_t,uint64_t,const float (&)[3]){++n;return true;});
    assert(r.status==S::stale&&n==0);
    // Callback failure retains the existing committed-prefix contract.
    r=h.advance(1,5100,80100,5000,[&](uint64_t,uint64_t,const float (&)[3]){return ++n!=3;});
    assert(r.status==S::apply_failed&&r.reached==15100&&n==3);
    assert(h.reset(2));assert(h.preflight(1,5100,80100,5000).status==S::epoch);
    std::printf("cases=%u ok=%u rejected=%u steps=%u history=%zu result=%zu\n",total,ok,rejected,steps,sizeof(CloneGyroHistory),sizeof(GyroHistoryPreflight));
}
