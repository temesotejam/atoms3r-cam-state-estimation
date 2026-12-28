#include "clone_thermal_retained_slot.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
// Shape-compatible fixture; this test does not execute the real replay kernel.
struct Q {float w,x,y,z;};
struct V {float x,y,z;};
struct Snapshot {PoseQualityTicket ticket;Q q;V rate;uint64_t observedUs,builtUs,maxGyroAgeUs,maxThermalAgeUs;};
using Slot=CloneThermalRetainedSlot<Snapshot>;
int main(){
    unsigned cases=0,stored=0,invalid=0,rejected=0,builds=0,clocks=0,legacyBuilds=0;
    const uint64_t t=10000;
    for(int64_t age:{-10001LL,-1LL,0LL,500LL,2500LL})
    for(int64_t duration:{-1LL,0LL,100LL,2600LL,5000LL})
    for(uint64_t lag:{0ULL,1000ULL,2000ULL})
    for(uint64_t gyro:{2500ULL,5000ULL,10000ULL})
    for(uint64_t thermal:{2500ULL,5000ULL,10000ULL})
    for(unsigned mode=0;mode<5;++mode) // current, duplicate, old, closed, stale
    for(unsigned bad=0;bad<4;++bad){ // normal, build fail, wrong ticket, wrong builtUs
        ++cases;Slot slot;
        assert(slot.initialize(1,1,t-1,true));
        auto old=slot.ticket();
        Snapshot previous={old,{1,0,0,0},{0,0,0},t-1,t-1,20000,20000};
        assert(slot.publish(old,&previous,t-1)==RetainedPublish::stored);
        assert(slot.advance(t,mode==4?PoseThermalProvenance::stale:PoseThermalProvenance::fresh));
        auto ticket=slot.ticket();
        if(mode==1){Snapshot s={ticket,{1,0,0,0},{0,0,0},t,t,20000,20000};assert(slot.publish(ticket,&s,t)==RetainedPublish::stored);}
        if(mode==3){assert(slot.close());ticket=slot.ticket();}
        if(mode==2)ticket=old;
        unsigned calls=0,bc=0;const int64_t begin=int64_t(t)+age,end=begin+duration;
        auto clock=[&](){return calls++==0?begin:end;};
        auto build=[&](const CloneThermalQualityLatch&,uint64_t now,Snapshot& s){
            ++bc;s={ticket,{1,0,0,0},{1,2,3},t-lag,now,gyro,thermal};
            if(bad==2)++s.ticket.epoch;
            if(bad==3)++s.builtUs;
            return bad!=1;
        };
        auto result=slot.buildAndPublishTimed(ticket,clock,build);
        bool preflight=mode==0||mode==4;
        bool start=preflight&&age>=0;
        bool ok=start&&duration>=0&&bad==0&&mode==0&&uint64_t(age+duration)<=gyro&&uint64_t(age+duration)+lag<=thermal;
        assert(calls==(preflight?(start?2u:1u):0u));assert(bc==unsigned(start));
        assert(result==(preflight?(ok?RetainedPublish::stored:RetainedPublish::invalidated):RetainedPublish::rejected));
        builds+=bc;clocks+=calls;
        if(ok)++stored;else if(preflight)++invalid;else ++rejected;
        Snapshot out{};out.builtUs=77;
        const uint64_t readTime=ok?uint64_t(end):t;
        bool retained=ok||mode==1||mode==2;
        assert(slot.read(readTime,out)==retained);
        if(ok){assert(out.builtUs==uint64_t(end)&&out.observedUs==t-lag&&out.ticket.sampleUs==t);}
        if(!retained)assert(out.builtUs==77);
        // All current attempts have consumed the ticket, including clock failures.
        const unsigned before=calls;
        if(preflight||mode==1||mode==3){
            assert(slot.buildAndPublishTimed(ticket,clock,build)==RetainedPublish::rejected);
            assert(calls==before);
            assert(slot.buildAndPublish(ticket,t,[&](const CloneThermalQualityLatch&,Snapshot&){++legacyBuilds;return false;})==RetainedPublish::rejected);
        }
    }
    assert(legacyBuilds==0);
    // Signed clock upper boundary; no timestamp addition inside the timed API.
    Slot s;const uint64_t last=uint64_t(INT64_MAX);
    assert(s.initialize(1,1,last-1,true));auto tk=s.ticket();
    assert(s.buildAndPublishTimed(tk,[]{return INT64_MAX;},[&](const CloneThermalQualityLatch&,uint64_t now,Snapshot& p){p={tk,{1,0,0,0},{0,0,0},last-1,now,1,1};return true;})==RetainedPublish::stored);
    Snapshot out{};assert(s.read(last,out)&&out.builtUs==last);
    std::printf("cases=%u stored=%u invalidated=%u rejected=%u builder=%u clocks=%u legacyDuplicateBuilder=%u slot=%zu snapshot=%zu\n",cases,stored,invalid,rejected,builds,clocks,legacyBuilds,sizeof(Slot),sizeof(Snapshot));
}
