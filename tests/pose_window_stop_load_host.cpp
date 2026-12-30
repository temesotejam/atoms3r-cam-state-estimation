#include "pose_window_stop_load.hpp"
#include "pose_window_retire.hpp"
#include <cassert>
#include <cstdio>
#include <thread>
using ase::PoseSlot;
using Gate=ase::PoseWindowStopLoad<4,2047>;
using Base=ase::PoseWindowRetire<4,2047>;
template<class G> void trace(G &g,unsigned slot,unsigned kind,bool stopFirst,unsigned horizon) {
    if(stopFirst) g.requestStop();
    const bool won=g.begin(slot);
    assert(won==!stopFirst);
    g.requestStop(); g.requestStop();
    assert(!g.begin(slot+1));
    uint32_t c=99,m=99,l=99;
    assert(!g.totals(c,m,l)&&c==99&&m==99&&l==99);
    if(won){
        assert(!g.retire(horizon));
        assert(!g.complete(static_cast<PoseSlot>(0)));
        assert(kind?g.complete(static_cast<PoseSlot>(kind)):g.abandon());
        assert(!g.retire(slot/4));
    }
    assert(g.retire(horizon));
    assert(g.totals(c,m,l));
    assert(c==horizon && m==4*horizon-unsigned(won&&kind) && l==unsigned(won&&kind==1));
    g.requestStop();
    assert(!g.retire(horizon)&&!g.begin(slot)&&!g.complete(PoseSlot::Fresh)&&!g.abandon());
}
int main(){
    unsigned cases=0, races=0, wonCount=0;
    for(unsigned slot=0;slot<32;++slot)for(unsigned kind=0;kind<=5;++kind)
      for(unsigned stop=0;stop<2;++stop)for(unsigned h=slot/4+1;h<=9;++h){
        Gate g; Base b; trace(g,slot,kind,stop,h); trace(b,slot,kind,stop,h); ++cases;
    }
    for(unsigned i=0;i<600;++i){
        Gate g; std::atomic<bool> go{false}, tried{false}, requested{false}; bool won=false;
        std::thread owner([&](){
            while(!go.load())std::this_thread::yield();
            if(i%3==1)while(!requested.load())std::this_thread::yield();
            won=g.begin(0); tried.store(true);
            while(!requested.load())std::this_thread::yield();
            assert(!g.begin(1));
            if(won){assert(!g.retire(1));assert(g.complete(PoseSlot::Late));}
            assert(g.retire(1));
        });
        go.store(true);
        if(i%3==0)while(!tried.load())std::this_thread::yield();
        g.requestStop(); requested.store(true);
        uint32_t c=0,m=0,l=0;
        while(!g.totals(c,m,l))std::this_thread::yield();
        owner.join();
        assert(c==1&&m==4-unsigned(won)&&l==unsigned(won));
        if(i%3!=2)assert(won==(i%3==0));
        ++races; wonCount+=won;
    }
    Gate g; for(unsigned j=0;j<4;++j){assert(g.begin(j));assert(!g.begin(j+1));assert(g.complete(PoseSlot::Reject));}
    assert(g.eligible(0,[](){return int64_t(100001);}));
    unsigned calls=0;
    assert(!g.eligible(0,[&](){if(calls++)g.requestStop();return int64_t(100001);}));
    assert(g.retire(1));
    std::printf("cases=%u threads=%u won=%u bytes=%zu base=%zu lockfree=%d\n",cases,races,wonCount,sizeof(Gate),sizeof(Base),g.lockFree());
}
