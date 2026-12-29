#include "pose_window_retire.hpp"
#include <cassert>
#include <cstdio>
#include <thread>
#include <limits>
#include <initializer_list>
using ase::PoseSlot;
using Gate=ase::PoseWindowRetire<4,2047>;
int main(){
    unsigned cases=0, admitted=0, races=0, started=0;
    const int64_t offsets[]={-1,0,99999,100000,100001,150000,199999,200000,200001,299999,204599999,204600000,204699999,204700000,204700001};
    const int64_t start=1234567;
    for(uint32_t w: {0u,1u,2u,2044u,2045u,2046u}) for(bool good:{false,true}) {
        Gate g;
        for(uint32_t i=0;i<4;++i){assert(g.begin(w*4+i));assert(g.complete(!good&&i==0?PoseSlot::Late:PoseSlot::Reject));}
        for(auto a:offsets)for(auto b:offsets){
            unsigned calls=0;
            bool v=g.eligible(start,[&](){return start+(calls++?b:a);});
            int64_t lo=(w+1)*100000LL,hi=lo+100000;
            bool oracle=good&&w<2046&&a>=lo&&b>=a&&b<hi;
            assert(v==oracle); ++cases; admitted+=v;
        }
        g.requestStop(); assert(!g.eligible(start,[&](){return start+(w+1)*100000LL;}));
    }
    for(uint32_t slot=0;slot<16;++slot)for(bool drop:{false,true})for(bool late:{false,true}){
        Gate g; assert(g.begin(slot)); g.requestStop();
        uint32_t closed=99,missing=99,l=99,target=slot/4+1;
        assert(!g.retire(target)); assert(!g.totals(closed,missing,l));
        assert(!g.begin(slot+1));
        assert(drop?g.abandon():g.complete(late?PoseSlot::Late:PoseSlot::Fresh));
        assert(!g.retire(target-1)); assert(g.retire(target));
        assert(g.totals(closed,missing,l));
        assert(closed==target&&missing==target*4-(!drop)&&l==(!drop&&late));
        assert(!g.begin(slot+1)&&!g.retire(target)&&!g.abandon()); ++cases;
    }
    for(unsigned i=0;i<2000;++i){
        Gate g; std::atomic<bool> go{false}, tried{false}; bool won=false;
        std::thread owner([&](){while(!go.load())std::this_thread::yield(); won=g.begin(0); tried.store(true); if(won)assert(g.complete(PoseSlot::Late)); while(g.begin(0))assert(false); while(!g.retire(1))std::this_thread::yield();});
        go.store(true); if(i%2==0)while(!tried.load())std::this_thread::yield(); g.requestStop();
        uint32_t c=0,m=0,l=0; while(!g.totals(c,m,l))std::this_thread::yield();
        owner.join(); assert(c==1&&m==4-uint32_t(won)&&l==uint32_t(won)); ++races; started+=won;
    }
    assert(started>=1000);
    Gate g; for(uint32_t i=0;i<4;++i){assert(g.begin(i));assert(g.complete(PoseSlot::Fresh));}
    unsigned calls=0; assert(!g.eligible(0,[&](){if(calls++)g.requestStop();return int64_t(100001);}));
    assert(!g.eligible(-1,[](){return std::numeric_limits<int64_t>::max();}));
    std::printf("cases=%u admitted=%u races=%u begin_won=%u bytes=%zu base=%zu lockfree=%d\n",cases,admitted,races,started,sizeof(Gate),sizeof(ase::PoseWindowClose<4,2047>),g.lockFree());
}
