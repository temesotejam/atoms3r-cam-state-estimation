#include "pose_visual_window_request.hpp"
#include "locked_camera_pool.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <atomic>
#include <thread>
using G=ase::PoseVisualWindowRequest<std::mutex>;
using P=ase::LockedCameraPool<4,2,std::mutex>;
template<class Clock,class Work>
bool run(G& g,P& p,unsigned ch,uint64_t window,Clock& clk,uint64_t budget,Work work){
    auto t=g.begin(ch,window,clk,budget);if(!t.id)return false;
    P::Frame f{};uint32_t v=0;bool ok=false;
    const bool leased=p.readExact(ch,t.seq,t.stamp,[&](const uint8_t* data,std::size_t n,const P::Frame& frame){
        if(!g.ready(t,clk,budget))return;
        f=frame;ok=work(data,n,v);
    });
    return g.finish(t,clk,f.sequence,f.driver_us,v,leased&&ok);
}
int main(){
    unsigned pubs=0,misses=0,paired=0;
    for(unsigned i=0;i<40;++i){
        G g;P p;uint8_t storage[16]{},buf[4]={1,2,3,4};P::Frame f,next;
        assert(p.bind(storage,4,sizeof(storage))&&p.publishCopy(buf,4,1,1,&f));++pubs;
        std::atomic<uint64_t> now{10};auto clk=[&]{return now.load();};
        auto good=[](const uint8_t* data,std::size_t n,uint32_t& v){assert(n==4);v=data[0];return true;};
        auto bad=[](const uint8_t*,std::size_t,uint32_t&){return false;};
        assert(g.open(1,f.sequence,f.driver_us,100,100,clk));
        assert(run(g,p,0,1,clk,1,good));
        if(i%2==0){
            assert(!run(g,p,1,1,clk,1,bad));assert(run(g,p,1,1,clk,1,good));
        }else{
            for(unsigned j=0;j<8;++j){assert(p.publishCopy(buf,4,2+j,2+j,&next));++pubs;}
            unsigned calls=0;
            assert(!run(g,p,1,1,clk,1,[&](const uint8_t*,std::size_t,uint32_t&){++calls;return true;}));
            assert(calls==0);++misses;
            assert(g.retarget(1,next.sequence,next.driver_us,clk));
            assert(run(g,p,0,1,clk,1,good));assert(run(g,p,1,1,clk,1,good));
        }
        G::Pair out;assert(g.consume(1,clk,out));assert(!g.consume(1,clk,out));++paired;
        assert(p.drained());g.close();
        assert(p.publishCopy(buf,4,11,11,&next));++pubs;now=12;
        assert(g.open(2,next.sequence,next.driver_us,100,100,clk));
        std::atomic<unsigned> ready{0};std::atomic<bool> release{false};bool result[2]{};
        auto worker=[&](unsigned ch){result[ch]=run(g,p,ch,2,clk,1,[&](const uint8_t* d,std::size_t n,uint32_t& v){
            ++ready;while(!release.load())std::this_thread::yield();assert(d[0]==1&&n==4);v=d[0];return true;
        });};
        std::thread a(worker,0),b(worker,1);while(ready.load()!=2)std::this_thread::yield();
        assert(!g.drained()&&!p.drained());
        for(unsigned j=0;j<8;++j){uint8_t different[4]={9,9,9,9};assert(p.publishCopy(different,4,12+j,12+j));++pubs;}
        if(i%2==0)g.stop();else now=100;
        release=true;a.join();b.join();assert(!result[0]&&!result[1]);
        assert(g.drained()&&p.drained()&&!g.consume(2,clk,out));
    }
    std::printf("PASS fixtures=40 paired=%u exact_misses=%u publishes=%u stopped_or_late_workers=80\n",paired,misses,pubs);
}
