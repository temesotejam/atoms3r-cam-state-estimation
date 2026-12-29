#include "pose_window_close.hpp"
#include <cassert>
#include <cstdio>
#include <thread>
#include <initializer_list>
using namespace ase;
int main() {
    unsigned conditions=0, oldUnreported=0;
    for(unsigned k=0;k<1296;++k) for(unsigned gap:{0u,1u,2u,7u,49u}) {
        PoseWindowClose<4,51> l; PoseWindowSplit<4,51> old;
        unsigned v=k,n[6]={},last=0;
        for(unsigned i=0;i<4;++i) { last=v%6;v/=6;++n[last];if(last){assert(l.record(i,static_cast<PoseSlot>(last)));assert(old.record(i,static_cast<PoseSlot>(last)));} }
        if(!old.read(0).timing)++oldUnreported;
        assert(l.advance(1)); auto r=l.read(0);
        assert(r.timing && r.quality && r.missing==n[0] && r.late==n[1] && r.reject==n[2] && r.unknown==n[3] && r.stale==n[4] && r.fresh==n[5]);
        assert(r.healthy()==(n[0]+n[1]==0));
        const auto p=l.publications(); assert(!l.record(3,PoseSlot::Late));assert(!l.advance(0));assert(l.publications()==p);
        assert(l.advance(gap+1));assert(l.publications()==p+(gap?1:0));
        if(gap){r=l.read(gap);assert(r.timing && r.quality && r.missing==4 && r.late==0 && !r.healthy());}
        assert(l.closed()==gap+1 && l.missing()==n[0]+gap*4 && l.late()==n[1]);
        assert(l.record((gap+1)*4+1,PoseSlot::Reject));assert(l.advance(gap+2));r=l.read(gap+1);
        assert(r.timing && r.quality && r.missing==3 && r.reject==1 && l.missing()==n[0]+gap*4+3);
        ++conditions;
    }
    using L=PoseWindowClose<100,2047>; L j;
    assert(j.record(0,PoseSlot::Late));assert(j.record(3,PoseSlot::Fresh));assert(j.advance(49));
    assert(j.closed()==49 && j.missing()==4898 && j.late()==1 && j.publications()==1);
    assert(j.advance(2047));assert(j.missing()==204698 && j.publications()==2 && !j.advance(2048) && !j.record(204699,PoseSlot::Fresh));
    L l; std::thread writer([&]{for(unsigned w=0;w<2047;++w){if(w%2==0)assert(l.record(w*100,PoseSlot::Fresh));assert(l.advance(w+1));}});
    unsigned hits=0;
    for(unsigned i=0;i<200000;++i){unsigned w=(i*17)%2047;auto r=l.read(w);if(r.timing){assert(r.missing==(w%2?100u:99u) && r.late==0);++hits;}if(r.quality)assert(r.fresh==(w%2?0u:1u));}
    writer.join();assert(l.closed()==2047 && l.missing()==204700-1024 && l.late()==0);assert(l.read(2046).fresh==1);
    // Force one verified cross-thread read per published window, without
    // claiming these handshakes model target scheduling or atomic latency.
    PoseWindowClose<4,2047> sync;
    std::atomic<unsigned> ready{0}, ack{0};
    std::thread sw([&]{for(unsigned w=0;w<2047;++w){assert(sync.record(w*4,PoseSlot::Stale));assert(sync.advance(w+1));ready.store(w+1,std::memory_order_release);while(ack.load(std::memory_order_acquire)!=w+1)std::this_thread::yield();}});
    for(unsigned w=0;w<2047;++w){while(ready.load(std::memory_order_acquire)!=w+1)std::this_thread::yield();auto r=sync.read(w);assert(r.timing && r.quality && r.missing==3 && r.stale==1);ack.store(w+1,std::memory_order_release);}
    sw.join();
    std::printf("conditions=%u oldUnreported=%u queries=200000 synchronized=2047 timingHits=%u sizeof=%zu old=%zu lockfree=%d\n",conditions,oldUnreported,hits,sizeof(l),sizeof(PoseWindowSplit<100,2047>),int(l.lockFree()));
}
