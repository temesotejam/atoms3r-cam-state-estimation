#include "clone_history_atomic.hpp"
#include <cassert>
#include <initializer_list>
#include <cstring>
#include <cstdio>
using namespace ase;
int main(){
    constexpr uint64_t base=(uint64_t(1)<<54)+123;
    const Vec3 bias={.01f,-.02f,.03f};
    constexpr float sg=1e-5f,sb=1e-7f;
    unsigned cases=0;
    for(unsigned n=6;n<=12;n+=3)for(unsigned phase=0;phase<101;++phase){
        const uint64_t split=base+5000+phase*49;
        CloneGyroHistory h;assert(h.reset(1));
        assert(h.push(1,base,4,0,0));assert(h.push(1,base+5000,0,4,0));
        assert(h.push(1,base+10000,0,0,4));
        CloneLifecycle clock,refClock;assert(clock.reset(1)&&refClock.reset(1));
        assert(clock.advance(base)&&refClock.advance(base));
        Quat q={1,0,0,0},refQ=q;CloneCovariance p{};
        for(unsigned i=0;i<6;++i)p.p[i][i]=.01f*(i+1);
        if(n>=9)assert(augmentClone(p,6));
        if(n==12)assert(augmentClone(p,9));
        CloneCovariance refP=p;CloneAtomicScratch s{},rs{};
        auto a=advanceCloneWithHistory(h,1,split,6000,q,p,n,clock,bias,sg,sb,s);
        assert(a.status==GyroHistoryStatus::ok&&a.reached==split&&clock.time()==split);
        assert(propagateCloneAtomic(refQ,refP,n,refClock,base,base+5000,{2,2,0},bias,sg,sb,rs));
        if(split>base+5000){
            const float f=float(split-(base+5000))/10000.f;
            assert(propagateCloneAtomic(refQ,refP,n,refClock,base+5000,split,{0,(1.f-f)*4,f*4},bias,sg,sb,rs));
        }
        assert(std::memcmp(&q,&refQ,sizeof q)==0&&std::memcmp(&p,&refP,sizeof p)==0);
        const auto oldP=p;const auto oldQ=q;
        a=advanceCloneWithHistory(h,2,base+10000,6000,q,p,n,clock,bias,sg,sb,s);
        assert(a.status==GyroHistoryStatus::epoch&&a.reached==split);
        a=advanceCloneWithHistory(h,1,base+10001,6000,q,p,n,clock,bias,sg,sb,s);
        assert(a.status==GyroHistoryStatus::wait&&a.reached==split);
        a=advanceCloneWithHistory(h,1,split,6000,q,p,n,clock,bias,sg,sb,s);
        assert(a.status==GyroHistoryStatus::ok&&a.reached==split);
        assert(clock.time()==split&&std::memcmp(&p,&oldP,sizeof p)==0&&std::memcmp(&q,&oldQ,sizeof q)==0);
        ++cases;
    }
    for(bool gap:{false,true}){
        CloneGyroHistory h;assert(h.reset(1));assert(h.push(1,base,0,0,0));
        assert(h.push(1,base+5000,0,0,0));assert(h.push(1,base+10000,1e6f,0,0,gap));
        CloneLifecycle c,rc;assert(c.reset(1)&&rc.reset(1));assert(c.advance(base)&&rc.advance(base));
        Quat q={1,0,0,0},rq=q;CloneCovariance p{},rp{};CloneAtomicScratch s{},rs{};
        auto a=advanceCloneWithHistory(h,1,base+10000,6000,q,p,6,c,bias,sg,sb,s);
        if(!gap)assert(propagateCloneAtomic(rq,rp,6,rc,base,base+5000,{0,0,0},bias,sg,sb,rs));
        assert(a.status==(gap?GyroHistoryStatus::gap:GyroHistoryStatus::apply_failed));
        assert(a.reached==rc.time()&&c.time()==rc.time());
        assert(std::memcmp(&p,&rp,sizeof p)==0&&std::memcmp(&q,&rq,sizeof q)==0);
        ++cases;
    }
    std::printf("history atomic cases=%u scratch=%zu\n",cases,sizeof(CloneAtomicScratch));
}
