#include "pose_visual_window_request.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
using G=ase::PoseVisualWindowRequest<std::mutex>;
int main(){
    unsigned cases=0,accepted=0,recovered=0,checks=0;
    for(unsigned a=0;a<4;++a)for(unsigned b=0;b<4;++b)
    for(unsigned retry=0;retry<3;++retry)for(unsigned ra=0;ra<4;++ra)for(unsigned rb=0;rb<4;++rb)
    for(unsigned revoke=0;revoke<3;++revoke)for(unsigned late=0;late<2;++late){
        G g;uint64_t now=120;auto clk=[&]{return now;};G::Pair out;
        assert(g.open(2,2,110,200,150,clk));
        unsigned modes[2]={a,b},again[2]={ra,rb};
        auto work=[&](unsigned c,unsigned mode,uint64_t seq,uint64_t stamp){
            auto t=g.begin(c,2,clk,5);assert(t.id&&g.ready(t,clk,5));
            assert(g.finish(t,clk,seq+(mode==3),stamp,42,mode==0||mode==3)==(mode==0));
            assert(!g.finish(t,clk,seq,stamp,42,true));
        };
        now=130;for(unsigned c=0;c<2;++c)work(c,modes[c],2,110);
        now=150;
        if(retry==1){for(unsigned c=0;c<2;++c)if(modes[c])work(c,again[c],2,110);}
        if(retry==2){assert(g.retarget(2,3,150,clk));for(unsigned c=0;c<2;++c)work(c,again[c],3,150);}
        if(revoke==1)g.close();
        if(revoke==2)g.stop();
        now=late?200:170;
        const bool good=!revoke&&!late&&(retry==2?ra==0&&rb==0:(a==0||(retry==1&&ra==0))&&(b==0||(retry==1&&rb==0)));
        assert(g.consume(2,clk,out)==good);++checks;
        if(good){assert(out.seq==(retry==2?3u:2u)&&out.window==2);++accepted;if(retry&& (a||b))++recovered;}
        assert(!g.consume(2,clk,out));++checks;assert(g.drained());++cases;
    }
    // Exact identity, deadline/freshness equality, stale ticket, retry cap,
    // close/drain before reopening, and invalidation during lease.
    G g;uint64_t now=10;auto clk=[&]{return now;};G::Pair out;
    assert(g.open(1,1,0,100,40,clk));
    auto a=g.begin(0,1,clk,0);assert(a.id);
    assert(!g.retarget(1,2,10,clk));auto fake=a;fake.stamp=1;
    assert(!g.finish(fake,clk,1,0,0,true));assert(!g.drained());
    assert(!g.finish(a,clk,1,1,0,true));
    auto b=g.begin(0,1,clk,0);assert(b.id);assert(!g.finish(a,clk,1,0,0,true));
    now=40;assert(!g.ready(b,clk,0));assert(!g.finish(b,clk,1,0,0,true));
    assert(!g.retarget(1,2,40,clk));assert(!g.begin(0,1,clk,0).id);
    g.close();assert(!g.open(1,2,40,100,40,clk));assert(g.open(2,2,40,100,40,clk));
    auto c=g.begin(0,2,clk,0);assert(c.id);g.close();assert(!g.drained());
    assert(!g.open(3,3,40,100,40,clk));assert(!g.ready(c,clk,0));assert(!g.finish(c,clk,2,40,0,true));
    assert(g.drained());assert(g.open(3,3,40,100,40,clk));assert(!g.consume(2,clk,out));
    assert(!g.begin(0,3,clk,40).id);g.stop();assert(g.drained());assert(!g.open(4,4,40,100,40,clk));
    std::printf("PASS conditions=%u oracle_checks=%u accepted=%u recovered=%u sizeof_owner=%zu ticket=%zu pair=%zu\n",cases,checks,accepted,recovered,sizeof(G),sizeof(G::Ticket),sizeof(G::Pair));
}
