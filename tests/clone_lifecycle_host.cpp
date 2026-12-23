#include "clone_lifecycle.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
int main(){
    unsigned checks=0;
    auto ck=[&](bool ok){++checks;assert(ok);};
    uint32_t rng=68001;
    auto sample=[&](){rng=1664525u*rng+1013904223u;return float(rng>>16)/65536.f-.5f;};
    for(unsigned trial=0;trial<600;++trial){
        float l[12][6];for(auto& row:l)for(float& x:row)x=sample();
        CloneCovariance p{};
        auto gram=[&](unsigned i,unsigned j){float s=0;for(unsigned k=0;k<6;++k)s+=l[i][k]*l[j][k];return s;};
        for(unsigned i=0;i<6;++i)for(unsigned j=0;j<6;++j)p.p[i][j]=gram(i,j);
        auto old=p;ck(augmentClone(p,6));
        for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)ck(p.p[i][j]==(i<9&&j<9?old.p[i<6?i:i-6][j<6?j:j-6]:0));
        // Synthetic live covariance after propagation; distinct current/ref factors.
        for(unsigned i=0;i<9;++i)for(unsigned j=0;j<9;++j)p.p[i][j]=gram(i,j);
        old=p;ck(augmentClone(p,9));
        for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)ck(p.p[i][j]==old.p[i<9?i:i-9][j<9?j:j-9]);
        // Synthetic posterior, not actual Joseph output.
        for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)p.p[i][j]=gram(i,j);
        old=p;promoteObservation(p);
        for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)ck(p.p[i][j]==(i<9&&j<9?old.p[i<6?i:i+3][j<6?j:j+3]:0));
        clearInactive(p,6);for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)ck(p.p[i][j]==(i<6&&j<6?old.p[i][j]:0));
    }
    unsigned cases=0,eligible=0;
    const uint64_t delays[]={0,1000,20000,20001,50000,50001,80000};
    for(auto dt:delays)for(unsigned flags=0;flags<4;++flags)for(unsigned bad=0;bad<7;++bad)for(auto limit:{20000u,50000u}){
        CloneLifecycle m;CloneTicket t{},next{};ck(m.reset(1));ck(m.advance(100000));
        ck(m.begin(1,1,100000,0,1,t)==CloneBegin::seed);
        ck(m.finish(t,true,false,1,0,1)==CloneFinish::seed);ck(m.advance(133333));
        ck(m.begin(1,2,133332,0,1,t)==CloneBegin::reject);
        ck(m.begin(1,2,133333,0,1,t)==CloneBegin::pair);ck(m.begin(1,3,133333,0,1,next)==CloneBegin::reject);
        ck(m.advance(133333+dt));if(bad==1)++t.epoch;if(bad==2)++t.refStamp;
        if(bad==6)ck(m.reset(2));
        const bool captured=flags&1,usable=flags&2;
        const auto r=m.finish(t,captured,usable,bad==5?3:2,bad==3?1:0,bad==4?2:1,50000,limit);
        const auto expected=(bad==1||bad==6)?CloneFinish::unmatched:(!captured||dt>50000||bad==4||bad==5)?CloneFinish::invalidate:(bad==0&&usable&&dt<=limit)?CloneFinish::eligible:CloneFinish::skip;
        ck(r==expected);eligible+=r==CloneFinish::eligible;
        const uint64_t ref=m.referenceSeq();ck(ref==(bad==1?1:(r==CloneFinish::skip||r==CloneFinish::eligible)?2:0));
        if(bad!=1)ck(m.finish(t,true,true,2,0,1)==CloneFinish::unmatched&&m.referenceSeq()==ref);
        ++cases;
    }
    CloneLifecycle m;CloneTicket a{},b{};ck(m.reset(1));ck(m.advance(1));ck(m.begin(1,1,1,0,1,a)==CloneBegin::seed);
    ck(m.reset(2));ck(m.advance(2));ck(m.begin(2,2,2,0,1,b)==CloneBegin::seed);
    ck(m.finish(a,true,true,1,0,1)==CloneFinish::unmatched);ck(m.finish(b,true,true,2,0,1)==CloneFinish::seed);
    ck(m.advance(3));ck(m.begin(2,3,3,0,2,b)==CloneBegin::seed);ck(m.finish(b,true,false,3,0,2)==CloneFinish::seed);
    ck(m.advance(140004));ck(m.begin(2,4,140004,0,2,b)==CloneBegin::seed);
    std::printf("cases=%u schedules=%u eligible=%u checks=%u ticket=%zu metadata=%zu covariance=%zu\n",600u,cases,eligible,checks,sizeof(CloneTicket),sizeof(CloneLifecycle),sizeof(CloneCovariance));
}
