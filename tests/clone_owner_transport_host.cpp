#include "clone_owner_transport.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using ase::CloneOwnerTransport;
using ase::OwnerFrameKey;
using S=CloneOwnerTransport::State;
using E=CloneOwnerTransport::End;
int main(){
    unsigned cases=0,timely=0,expired=0,drained=0;
    for(uint64_t lag: {0ULL,5000ULL,10000ULL,20000ULL,30000ULL,50000ULL})
    for(uint64_t work: {0ULL,2000ULL,8000ULL,20000ULL,40000ULL,60000ULL})
    for(unsigned timer=0;timer<2;++timer)
    for(unsigned reset=0;reset<2;++reset)
    for(unsigned phase=0;phase<10;++phase){
        CloneOwnerTransport g;
        const uint64_t t=100000+500*phase, start=t+lag, end=start+work;
        const OwnerFrameKey k={1,1,t}, newer={reset?2ULL:1ULL,2,end+100000};
        assert(g.reset(1));
        assert(!g.begin(k,t,start,false));
        assert(!g.begin(k,t+1,start,true));
        assert(g.begin(k,t,start,true));
        assert(!g.begin({1,2,t},t,start,true));
        assert(g.complete({1,1,t+1},start)==E::unmatched);
        if(reset){assert(g.reset(2));assert(!g.reset(2));assert(g.state()==S::draining);}
        const bool late=end-t>50000;
        if(timer&&late){
            assert(g.expire(t+50001)==!reset);
            assert(!g.expire(t+50001));
            assert(g.state()==S::draining);
            assert(!g.begin({newer.epoch,2,t+50001},t+50001,t+50001,true));
        }
        const E expect=(reset||(timer&&late))?E::drained:(late?E::expired:E::timely);
        assert(g.complete(k,end)==expect);
        timely+=expect==E::timely;expired+=expect==E::expired;drained+=expect==E::drained;
        assert(g.state()==S::idle);
        assert(g.complete(k,end)==E::unmatched);
        assert(!g.begin({newer.epoch,1,newer.stamp},newer.stamp,newer.stamp,true));
        assert(g.begin(newer,newer.stamp,newer.stamp,true));
        assert(g.complete(k,newer.stamp)==E::unmatched);
        assert(g.complete(newer,newer.stamp-1)==E::bad_clock);
        assert(g.state()==S::pending);
        assert(g.complete(newer,newer.stamp)==E::timely);
        ++cases;
    }
    CloneOwnerTransport g;
    assert(g.reset(1));
    assert(!g.begin({1,1,100},100,50101,true));
    assert(g.begin({1,1,50200},50200,50200,true));
    assert(!g.expire(100200)); // exactly 50ms allowed
    assert(g.expire(100201));
    assert(g.reset(2));assert(g.reset(3));
    assert(!g.begin({3,2,100202},100202,100202,true));
    assert(g.complete({1,1,50200},100203)==E::drained);
    assert(g.begin({3,2,UINT64_MAX-1},UINT64_MAX-1,UINT64_MAX-1,true));
    assert(g.complete({3,2,UINT64_MAX-1},UINT64_MAX)==E::timely);
    std::printf("cases=%u timely=%u expired=%u drained=%u sizeof=%zu key=%zu\n",cases,timely,expired,drained,sizeof(g),sizeof(OwnerFrameKey));
}
