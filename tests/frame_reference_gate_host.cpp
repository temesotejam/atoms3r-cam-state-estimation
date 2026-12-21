#include "frame_reference_gate.hpp"
#include <cstdlib>
#include <cstdio>
using G=ase::FrameReferenceGate;
using S=G::Status;
static unsigned checks=0;
static void check(bool b) { ++checks; if(!b) std::abort(); }
int main() {
    const unsigned periods[]={100000,50000,33333}, delays[]={0,10000,20000,40000,50000,60000};
    for(auto dt:periods) for(auto d:delays) {
        G g; unsigned count=0;
        for(uint64_t i=1;i<=101;++i) {
            const uint64_t t=1000000+i*dt,n=t+d;
            auto p=g.begin(i,t,n,n,1);
            if(d>50000) { check(p.status==S::stale); continue; }
            check(p.status==(i==1?S::seed:S::candidate));
            check(p.refSeq==(i==1?0:i-1));
            check(g.finish(i,true,true,n,1)==(i>1));
            if(i>1) { check(g.publish(i,n,1)); ++count; }
        }
        check(count==(d<=50000?100u:0u));
        std::printf("period=%u delay=%u accepted=%u\n",dt,d,count);
    }
    G g(G::Config{90000,140000,50000,50000});
    auto b=[&](uint64_t s,uint64_t t,uint64_t e=1){return g.begin(s,t,t+20000,t+20000,e);};
    check(b(1,1000000).status==S::seed);
    check(b(2,1033333).status==S::busy);
    check(!g.finish(2,true,true,1020000,1));
    check(!g.finish(1,true,true,1020000,1)&&g.hasReference());
    check(b(1,1000000).status==S::sequence);
    check(b(2,1033333).status==S::skip);
    check(b(3,1066666).status==S::skip);
    auto p=b(4,1100000); check(p.status==S::candidate&&p.refSeq==1);
    check(!g.finish(4,false,true,1120000,1)&&!g.hasReference());
    check(b(5,1200000).status==S::seed);
    check(!g.finish(5,true,true,1220000,1));
    check(b(6,1300000).status==S::candidate);
    check(!g.finish(6,true,false,1320000,1)&&g.hasReference());
    check(!g.publish(6,1320000,1));
    check(b(7,1400000).status==S::candidate);
    check(g.finish(7,true,true,1420000,1));
    check(!g.publish(7,1450001,1));
    check(!g.publish(7,1420000,1)); // expired ticket cannot be revived
    check(b(8,1500000).status==S::candidate);
    check(g.finish(8,true,true,1520000,1));
    check(b(9,1533333).status==S::skip);
    check(!g.publish(8,1553333,1));
    check(b(10,1600000).status==S::candidate);
    check(!g.finish(10,true,true,1620000,2)&&!g.hasReference());
    check(b(11,1700000,2).status==S::seed);
    check(!g.finish(11,true,true,1720000,2));
    check(b(12,1800000,2).status==S::candidate);
    check(g.finish(12,true,true,1820000,2));
    check(!g.publish(12,1820000,3));
    check(!g.publish(12,1820000,2));
    check(b(13,1900000,3).status==S::seed);
    g.reset(); check(!g.finish(13,true,true,1920000,3));
    check(b(13,1900000,3).status==S::sequence);
    check(b(14,2000000,3).status==S::seed);
    check(!g.finish(14,true,true,2019999,3)&&!g.hasReference());
    check(b(15,2100000,3).status==S::seed);
    check(!g.finish(15,true,true,2120000,3));
    check(b(16,2300000,3).status==S::seed); // long gap
    check(!g.finish(16,true,true,2350001,3)&&!g.hasReference());
    check(b(17,2400000,3).status==S::seed);
    check(!g.finish(17,true,true,2420000,3));
    check(b(18,2400000,3).status==S::time&&!g.hasReference());
    G bad(G::Config{10,1,1,1}); check(bad.begin(1,1,1,1,1).status==S::config);
    std::printf("PASS checks=%u gate=%zu plan=%zu\n",checks,sizeof(G),sizeof(G::Plan));
}
