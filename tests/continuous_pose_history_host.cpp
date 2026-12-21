#include "continuous_pose_history.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
#include <atomic>
#include <limits>
using H=ase::ContinuousPoseHistory<128,std::mutex>;
static const ase::Quat id={1,0,0,0};
int main(){
    H h;H::Pair p{};ase::Quat q{};int published=0;
    assert(h.push(0,0,id)==H::Push::stored);auto e=h.epoch();
    assert(h.push(5000,0,id)==H::Push::stored);
    assert(h.push(10000,0,id)==H::Push::stored);
    assert(!h.pair(0,5000,e,p)); // tentative tail
    assert(h.push(15000,15000,id)==H::Push::stored);
    assert(h.epoch()!=e&&!h.pair(0,15000,h.epoch(),p));
    assert(h.push(20000,20000,{-1,0,0,0})==H::Push::stored);e=h.epoch();
    assert(h.pair(16000,19000,e,p));
    assert(H::interpolate(p.first,p.t0,q)&&std::fabs(q.w)>0.99999f);
    assert(h.withCurrent(e,[&]{++published;}));
    std::thread reset([&]{h.invalidate();});reset.join();
    assert(!h.withCurrent(e,[&]{++published;})&&published==1);
    assert(h.push(20001,20000,id)==H::Push::wait_gyro);
    assert(h.push(25000,25000,id)==H::Push::stored);
    e=h.epoch();assert(h.push(30000,30000,{0,1,0,0})==H::Push::stored);
    assert(h.epoch()!=e&&!h.pair(25000,30000,h.epoch(),p));
    assert(h.push(30000,30000,id)==H::Push::bad_time);
    assert(h.push(35000,35000,{std::numeric_limits<float>::quiet_NaN(),0,0,0})==H::Push::unusable);
    assert(h.epoch()==0);h.resetClock();assert(h.push(0,0,id)==H::Push::stored);
    H finalized;assert(finalized.push(0,0,id)==H::Push::stored);
    auto fe=finalized.epoch();assert(finalized.push(2500,0,id)==H::Push::stored);
    assert(!finalized.pair(0,2500,fe,p));
    assert(finalized.push(5000,5000,id)==H::Push::stored);
    assert(finalized.pair(0,2500,fe,p));
    H ring;uint32_t seed=0x12345678;unsigned checks=0;
    for(uint64_t i=0;i<512;++i){
        const auto t=i*5000;assert(ring.push(t,t,id)==H::Push::stored);
        const auto oldest=(i>127?i-127:0)*5000;
        for(int j=0;j<20;++j){
            seed=1664525u*seed+1013904223u;auto a=uint64_t(seed%2600000u);
            seed=1664525u*seed+1013904223u;auto b=uint64_t(seed%2600000u);
            if(a>b){auto z=a;a=b;b=z;}
            const bool expected=a>=oldest&&a<b&&b<=t;
            assert(ring.pair(a,b,ring.epoch(),p)==expected);
            if(expected){assert(p.first.a.t==a/5000*5000&&p.first.b.t==(a+4999)/5000*5000);
                assert(p.second.a.t==b/5000*5000&&p.second.b.t==(b+4999)/5000*5000);}
            ++checks;
        }
    }
    // Two actual host threads: snapshots and epoch-gated commits while writer resets.
    H shared;std::atomic<bool> done{false},started{false};
    std::atomic<uint64_t> latest{0};unsigned reads=0;
    std::thread writer([&]{for(uint64_t i=1;i<=20000;++i){
        if(i%97==0)shared.invalidate();
        assert(shared.push(i*5000,i*5000,id)==H::Push::stored);latest=i*5000;
        if(i==2)while(!started)std::this_thread::yield();
    }done=true;});
    std::thread reader([&]{while(latest<10000)std::this_thread::yield();
        do {const auto t=latest.load(),epoch=shared.epoch();H::Pair s{};
            if(shared.pair(t-5000,t,epoch,s)){assert(s.first.a.t==t-5000&&s.second.b.t==t);shared.withCurrent(s.epoch,[&]{++reads;});}
            started=true;
        }while(!done);});
    writer.join();reader.join();assert(reads>0);
    std::printf("PASS queries=%u writer=20000 concurrent_publications=%u sizeof_history=%zu sizeof_pair=%zu\n",checks,reads,sizeof(H),sizeof(H::Pair));
}
