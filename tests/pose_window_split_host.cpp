#include "pose_window_split.hpp"
#include <cassert>
#include <cstdio>
#include <thread>
using namespace ase;
template<unsigned T> void exhaustive(unsigned total) {
    for(unsigned c=0;c<total;++c) {
        PoseWindowSplit<T,3> l; unsigned v=c,n[6]={},last=0;
        for(unsigned i=0;i<T;++i) {
            last=v%6; v/=6; ++n[last];
            if(last) assert(l.record(i,static_cast<PoseSlot>(last)));
        }
        auto r=l.read(0);
        assert(r.timing==(last!=0) && r.quality==(last!=0));
        if(last) {
            assert(r.missing==n[0] && r.late==n[1]);
            assert(r.timely==T-n[0]-n[1]);
            assert(r.reject==n[2] && r.unknown==n[3] && r.stale==n[4] && r.fresh==n[5]);
            assert(r.healthy()==(n[0]+n[1]==0));
        }
        assert(!l.read(1).timing);
        for(unsigned i=2*T;i<3*T;++i) assert(l.record(i,PoseSlot::Fresh));
        assert(l.read(2).healthy() && !l.read(0).timing);
        assert(!l.record(3*T-1,PoseSlot::Fresh) && !l.record(3*T,PoseSlot::Fresh));
    }
}
int main() {
    exhaustive<3>(216); exhaustive<4>(1296);
    using L=PoseWindowSplit<100,2047>;
    L l;
    assert(!l.record(0,static_cast<PoseSlot>(0)));
    auto pack=[](unsigned w,unsigned a,unsigned b,unsigned c=0){return ((w+1)<<21)|(c<<14)|(b<<7)|a;};
    for(unsigned w=0;w<3;++w) for(unsigned t=0;t<4;++t) for(unsigned q=0;q<4;++q) {
        auto r=L::decode(w,t==3?0:pack(t,100,100),q==3?0:pack(q,80,70,60));
        assert(r.healthy()==(t==w)); assert(r.quality==(t==w && q==w));
    }
    assert(!L::decode(0,pack(0,99,100),0).timing);
    assert(!L::decode(0,pack(0,100,100),pack(0,80,81,60)).quality);
    std::thread writer([&]{for(unsigned w=0;w<2047;++w) for(unsigned i=0;i<100;++i)
        assert(l.record(w*100+i,w%2?PoseSlot::Reject:PoseSlot::Fresh));});
    unsigned timing=0,quality=0;
    for(unsigned j=0;j<200000;++j) {
        unsigned w=(j*17u)%2047; auto r=l.read(w);
        if(r.timing){++timing;assert(r.healthy());}
        if(r.quality){++quality;assert(r.timing && r.fresh==(w%2?0u:100u) && r.reject==(w%2?100u:0u));}
    }
    writer.join();
    auto last=l.read(2046); assert(last.healthy() && last.quality && last.fresh==100);
    assert(!l.read(2047).timing && !l.record(204700,PoseSlot::Fresh));
    std::printf("1512 exhaustive, 48 mixed, 200000 queries PASS; timing=%u quality=%u sizeof=%zu lockfree=%d\n",timing,quality,sizeof(l),int(l.lockFree()));
}
