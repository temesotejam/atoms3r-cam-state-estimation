#include "pose_visual_group.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
#include <atomic>
using G=ase::PoseVisualGroup<std::mutex>;
int main(){
    unsigned cases=0,accepted=0;
    for(unsigned seq=1;seq<=2;++seq)for(unsigned stamp=1;stamp<=2;++stamp)
    for(unsigned ok=0;ok<2;++ok)for(unsigned revoke=0;revoke<3;++revoke)
    for(unsigned now=3;now<13;++now)for(unsigned age=1;age<13;++age){
        G g;uint64_t t=2;auto clock=[&]{return t;};
        auto a=g.begin(0,clock,10,0),b=g.begin(1,clock,11,0);assert(a.id&&b.id);
        t=3;assert(g.finish(a,clock,20,1,1,7,true));
        assert(g.finish(b,clock,20,seq,stamp,8,ok)==bool(ok));
        G::Pair p,out;bool copied=g.snapshot(clock,20,20,p);
        assert(copied==bool(ok&&seq==1&&stamp==1));
        if(revoke==1)g.invalidate();
        if(revoke==2)g.stop();
        t=now;bool used=copied&&g.consume(p,clock,age,20,out);
        bool expected=copied&&revoke==0&&now<10&&now-1<age;
        assert(used==expected);if(used){++accepted;assert(out.a.value==7&&out.b.value==8);assert(!g.consume(p,clock,age,20,out));}
        ++cases;
    }
    // Old tickets cannot finish newer work or release an in-flight worker.
    G g;uint64_t t=2;auto clock=[&]{return t;};
    G foreign;auto f=foreign.begin(0,clock,100,0);
    auto a=g.begin(0,clock,100,0);assert(!g.finish(f,clock,100,1,1,0,true));g.invalidate();assert(!g.begin(0,clock,100,0).id);
    assert(!g.finish(a,clock,100,1,1,0,true));auto b=g.begin(0,clock,100,0);assert(b.id);
    assert(!g.finish(a,clock,100,1,1,0,true));g.stop();assert(!g.retired());
    assert(!g.finish(b,clock,100,1,1,0,true)&&g.retired());
    // New results supersede copied pair. New generation rejects old copy even with same sequence.
    G h;G::Pair p,out;
    auto publish=[&](uint64_t seq){for(unsigned ch=0;ch<2;++ch){auto x=h.begin(ch,clock,100,0);assert(x.id&&h.finish(x,clock,100,seq,1,ch,true));}};
    publish(1);assert(h.snapshot(clock,100,100,p));publish(2);assert(!h.consume(p,clock,100,100,out));
    assert(h.snapshot(clock,100,100,p));h.invalidate();publish(2);assert(!h.consume(p,clock,100,100,out));
    assert(h.snapshot(clock,100,100,p)&&h.consume(p,clock,100,100,out));
    for(int i=0;i<200;++i){
        G x;std::atomic<unsigned> ready{0};std::atomic<bool> release{false};
        auto clk=[](){return uint64_t(2);};
        auto worker=[&](unsigned ch){auto ticket=x.begin(ch,clk,100,0);assert(ticket.id);++ready;
            while(!release.load())std::this_thread::yield();
            assert(!x.finish(ticket,clk,100,1,1,0,true));};
        std::thread w0(worker,0),w1(worker,1);while(ready.load()!=2)std::this_thread::yield();
        x.stop();assert(!x.retired());release.store(true);w0.join();w1.join();assert(x.retired());
    }
    std::printf("PASS cases=%u accepted=%u threads=200 sizeof_group=%zu pair=%zu\n",cases,accepted,sizeof(G),sizeof(G::Pair));
}
