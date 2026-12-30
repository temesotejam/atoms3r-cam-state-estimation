#include "pose_visual_group.hpp"
#include "locked_camera_pool.hpp"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
using Group=ase::PoseVisualGroup<std::mutex>;
using Pool=ase::LockedCameraPool<4,2,std::mutex>;
// Candidate glue: caller owns one channel and one pool client; fixed pool
// lifetime, monotonic common clock, nonthrowing work without external effects.
// Stop during work is rejected by finish, not asynchronous cancellation.
template<class Clock,class Work>
bool run(Group& g,Pool& p,unsigned ch,Clock& clock,const Pool::Frame& exact,
         uint64_t deadline,uint64_t age,uint64_t budget,Work work){
    auto t=g.begin(ch,clock,deadline,budget);
    if(!t.id)return false;
    Pool::Frame candidate{};uint32_t value=0;bool ok=false;
    bool leased=p.readExact(ch,exact.sequence,exact.driver_us,
        [&](const uint8_t* data,std::size_t n,const Pool::Frame& f){
            const auto now=clock();
            if(now>=deadline||budget>=deadline-now||now<f.driver_us||now-f.driver_us>=age)return;
            candidate=f;ok=work(data,n,value);
        });
    // Pool's local RAII Lease has been destroyed before finish is entered.
    return g.finish(t,clock,age,candidate.sequence,candidate.driver_us,value,leased&&ok);
}
int main(){
    unsigned publishes=0,paired=0,revoked=0,mismatch=0;
    for(unsigned mode=0;mode<3;++mode)for(unsigned distinct=0;distinct<2;++distinct)
    for(unsigned i=0;i<40;++i){
        Group g;Pool p;uint8_t storage[64]{},a[16],b[16];
        for(unsigned k=0;k<16;++k){a[k]=uint8_t(k+1);b[k]=uint8_t(k+41);}
        Pool::Frame first,second;
        assert(p.bind(storage,16,sizeof(storage)));
        assert(p.publishCopy(a,16,1,1,&first)&&p.publishCopy(b,16,2,2,&second));
        publishes+=2;
        std::atomic<unsigned> ready{0};std::atomic<bool> release{false};
        auto clk=[](){return uint64_t(100);};bool accepted[2]={false,false};
        auto worker=[&](unsigned ch){
            const bool useB=ch==1&&distinct;const auto& frame=useB?second:first;
            accepted[ch]=run(g,p,ch,clk,frame,1000,1000,10,
                [&](const uint8_t* data,std::size_t n,uint32_t& out){
                    assert(n==16);++ready;
                    while(!release.load())std::this_thread::yield();
                    const unsigned offset=useB?41:1;
                    for(unsigned k=0;k<n;++k)assert(data[k]==k+offset);
                    out=data[0]+data[15];return true;
                });
        };
        std::thread w0(worker,0),w1(worker,1);
        while(ready.load()!=2)std::this_thread::yield();
        assert(!p.drained());
        if(mode==1){g.stop();assert(!g.retired());}
        if(mode==2)g.invalidate();
        std::thread producer([&]{uint8_t buf[16]{};
            for(unsigned j=0;j<32;++j){for(auto& v:buf)v=uint8_t(100+j);
                assert(p.publishCopy(buf,16,3+j,3+j));}
        });
        producer.join();publishes+=32;
        assert(!p.drained());release.store(true);w0.join();w1.join();assert(p.drained());
        Group::Pair pair,out;
        assert(accepted[0]==(mode==0)&&accepted[1]==(mode==0));
        assert(g.snapshot(clk,1000,1000,pair)==(mode==0&&!distinct));
        if(mode==0&&!distinct){assert(g.consume(pair,clk,1000,1000,out));
            assert(out.a.seq==first.sequence&&out.a.value==17&&out.b.value==17);
            assert(!g.consume(pair,clk,1000,1000,out));++paired;}
        else if(mode==0)++mismatch;else ++revoked;
        if(mode==1)assert(g.retired());
    }
    // Old pair can still be eligible after both channels fail a newer request.
    Group g;Pool p;uint8_t storage[16]{},a[4]={1,2,3,4};Pool::Frame first,newer;
    assert(p.bind(storage,4,sizeof(storage))&&p.publishCopy(a,4,1,1,&first));
    uint64_t now=10;auto clk=[&]{return now;};
    auto good=[](const uint8_t* data,std::size_t,uint32_t& v){v=data[0];return true;};
    auto bad=[](const uint8_t*,std::size_t,uint32_t&){return false;};
    for(unsigned ch=0;ch<2;++ch)assert(run(g,p,ch,clk,first,100,100,0,good));
    assert(p.publishCopy(a,4,2,2,&newer));
    for(unsigned ch=0;ch<2;++ch)assert(!run(g,p,ch,clk,newer,100,100,0,bad));
    Group::Pair pair,out;assert(g.snapshot(clk,100,100,pair)&&pair.a.seq==first.sequence);
    assert(g.consume(pair,clk,100,100,out));
    for(unsigned j=0;j<8;++j)assert(p.publishCopy(a,4,3+j,3+j));
    unsigned called=0;assert(!run(g,p,0,clk,first,100,100,0,
        [&](const uint8_t*,std::size_t,uint32_t&){++called;return true;}));
    assert(called==0&&p.drained());g.stop();assert(g.retired());
    std::printf("PASS fixtures=240 publishes=%u paired=%u mismatch=%u revoked=%u sizeof_group=%zu\n",
                publishes,paired,mismatch,revoked,sizeof(Group));
}
