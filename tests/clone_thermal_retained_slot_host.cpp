#include "clone_thermal_retained_slot.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <type_traits>
#include <initializer_list>
using namespace ase;
// Layout-compatible test fixture for #173; not the actual history/step builder.
struct Q {float w,x,y,z;};
struct V {float x,y,z;};
struct Snapshot {
    PoseQualityTicket ticket;
    Q q; V rate;
    uint64_t observedUs,builtUs,maxGyroAgeUs,maxThermalAgeUs;
};
using Slot=CloneThermalRetainedSlot<Snapshot>;
static Snapshot sample(PoseQualityTicket t,uint64_t gyro,uint64_t thermal,float value=1){
    return {t,{1,0,0,0},{value,0,0},t.sampleUs,t.sampleUs,gyro,thermal};
}
int main(){
    static_assert(!std::is_copy_constructible<Slot>::value,"owner must not be copied");
    unsigned cases=0,accepted=0,duplicate=0;
    const uint64_t t=10000;
    for(unsigned event=0;event<12;++event)
    for(uint64_t gyro:{100ULL,200ULL,300ULL})
    for(uint64_t thermal:{100ULL,200ULL,300ULL})
    for(uint64_t now:{t-1,t,t+99,t+100,t+101,t+199,t+200,t+201,t+299,t+300,t+301,t+400}){
        Slot s;assert(s.initialize(1,1,t,true));const auto old=s.ticket();
        auto original=sample(old,gyro,thermal);assert(s.publish(old,&original,t)==RetainedPublish::stored);
        original.rate.x=99; // producer changes its source; private slot is immutable
        assert(s.advance(t+100,PoseThermalProvenance::fresh));const auto next=s.ticket();
        auto newer=sample(next,gyro,thermal,2);
        switch(event){
            case 0:break;
            case 1:assert(s.publish(next,nullptr,t+100)==RetainedPublish::invalidated);break;
            case 2:assert(s.publish(next,nullptr,t+100)==RetainedPublish::invalidated);assert(s.advance(t+200,PoseThermalProvenance::fresh));break;
            case 3:assert(s.publish(next,&newer,t+100)==RetainedPublish::stored);break;
            case 4:assert(s.publish(old,&original,t+100)==RetainedPublish::rejected);break;
            case 5:assert(s.gap());assert(s.anchor(PoseAnchorEvidence::tilt,true,t+100));newer.ticket=s.ticket();assert(s.publish(s.ticket(),&newer,t+100)==RetainedPublish::invalidated);break;
            case 6:assert(s.close());assert(s.rebase(2,2,t+100,true));break;
            case 7:assert(s.advance(t+200,PoseThermalProvenance::stale));break;
            case 8:assert(s.publish(next,&newer,t+100)==RetainedPublish::stored);newer.rate.x=77;assert(s.publish(next,&newer,t+100)==RetainedPublish::rejected);++duplicate;break;
            case 9:newer.rate.x=std::numeric_limits<float>::infinity();assert(s.publish(next,&newer,t+100)==RetainedPublish::invalidated);break;
            case 10:assert(s.publish(next,&original,t+100)==RetainedPublish::rejected);break;
            case 11:assert(s.publish(next,nullptr,t+100)==RetainedPublish::invalidated);assert(s.advance(t+200,PoseThermalProvenance::fresh));newer=sample(s.ticket(),gyro,thermal,3);assert(s.publish(s.ticket(),&newer,t+200)==RetainedPublish::stored);break;
        }
        const bool keep=event==0||event==4||event==10;
        const bool replace=event==3||event==8||event==11;
        const uint64_t source=keep?t:event==11?t+200:t+100;
        const uint64_t latest=(event==2||event==7||event==11)?t+200:t+100;
        const bool expected=(keep||replace)&&now>=latest&&now-source<=gyro&&now-source<=thermal;
        Snapshot out{};out.rate.x=-1;
        assert(s.read(now,out)==expected);
        if(expected){++accepted;assert(out.ticket.sampleUs==source&&out.rate.x==(keep?1:event==11?3:2));out.rate.x=999;assert(s.read(now,out)&&out.rate.x!=999);}
        else assert(out.rate.x==-1);
        ++cases;
    }
    // Gyro-only and temperature-only expiry, distinct from a prediction budget.
    Slot a;assert(a.initialize(1,1,t,true));auto x=sample(a.ticket(),100,300);
    assert(a.publish(a.ticket(),&x,t)==RetainedPublish::stored);Snapshot out{};
    assert(a.read(t+100,out)&&!a.read(t+101,out));
    Slot b;assert(b.initialize(1,1,t,true));x=sample(b.ticket(),300,100);
    assert(b.publish(b.ticket(),&x,t)==RetainedPublish::stored);
    assert(b.read(t+100,out)&&!b.read(t+101,out));
    // A newly constructed owner never authorizes a caller-held copy via read.
    Slot c;assert(c.initialize(1,1,t,true));assert(!c.read(t,out));
    std::printf("cases=%u accepted=%u duplicate=%u snapshot=%zu slot=%zu\n",cases,accepted,duplicate,sizeof(Snapshot),sizeof(Slot));
}
