#include "clone_thermal_retained_slot.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>
#ifndef ASE_RETAINED_MATCH_FIXTURE
#include "clone_thermal_pose_snapshot.hpp"
#else
namespace ase {
struct ThermalPoseSnapshot {
    PoseQualityTicket ticket;
    struct {float w,x,y,z;} q;
    struct {float x,y,z;} rate;
    uint64_t observedUs,builtUs,maxGyroAgeUs,maxThermalAgeUs;
};
}
#endif
using namespace ase;
using Slot=CloneThermalRetainedSlot<ThermalPoseSnapshot>;
static bool same(PoseQualityTicket a,PoseQualityTicket b){
    return a.epoch==b.epoch&&a.revision==b.revision&&a.generation==b.generation&&a.sampleUs==b.sampleUs;
}
static ThermalPoseSnapshot snapshot(const Slot& s,uint64_t age,uint64_t thermalAge){
    auto t=s.ticket();return {t,{1,0,0,0},{2,1,0},t.sampleUs-3,t.sampleUs,age,thermalAge};
}
int main(){
    unsigned scenarios=0,checks=0,accepted=0,advanceOldAccepted=0,wrongTicketAccepted=0;
    const uint64_t max=std::numeric_limits<uint64_t>::max();
    for(uint64_t t:{uint64_t{1000},uint64_t{1000000},max-1000})
    for(uint64_t age:{uint64_t{5},uint64_t{50},uint64_t{500}})
    for(uint64_t thermalAge:{uint64_t{5},uint64_t{50},uint64_t{500}})
    for(unsigned event=0;event<10;++event){
        ++scenarios;Slot slot;assert(slot.initialize(1,1,t-1,true));
        assert(slot.advance(t,PoseThermalProvenance::fresh));
        auto p=snapshot(slot,age,thermalAge);auto old=p.ticket;
        assert(slot.publish(old,&p,t)==RetainedPublish::stored);
        switch(event){
        case 0:break;
        case 1:assert(slot.advance(t+1,PoseThermalProvenance::fresh));break;
        case 2:{assert(slot.advance(t+1,PoseThermalProvenance::fresh));auto n=snapshot(slot,age,thermalAge);assert(slot.publish(n.ticket,&n,t+1)==RetainedPublish::stored);break;}
        case 3:assert(slot.gap());break;
        case 4:assert(slot.close());break;
        case 5:assert(slot.advance(t+1,PoseThermalProvenance::stale));break;
        case 6:assert(slot.advance(t+1,PoseThermalProvenance::fresh));assert(slot.publish(slot.ticket(),nullptr,t+1)==RetainedPublish::invalidated);break;
        case 7:assert(slot.anchor(PoseAnchorEvidence::full,true,t));break;
        case 8:assert(slot.close());assert(slot.rebase(2,2,t,true));break;
        case 9:assert(slot.publish(old,&p,t)==RetainedPublish::rejected);break;
        }
        const PoseQualityTicket probes[]={old,slot.ticket(),{2,old.revision,old.generation,old.sampleUs},
            {old.epoch,2,old.generation,old.sampleUs},{old.epoch,old.revision,old.generation+1,old.sampleUs},
            {old.epoch,old.revision,old.generation,old.sampleUs+2},{}};
        for(uint64_t now:{t-1,t,t+1,t+2,t+5,t+49,t+50,t+51,t+499,t+500,t+501}){
            ThermalPoseSnapshot out{};const bool readable=slot.read(now,out);
            for(unsigned i=0;i<7;++i){
                const bool actual=slot.matchesRetained(probes[i],now);
                const bool expected=readable&&same(out.ticket,probes[i]);
                assert(actual==expected);++checks;accepted+=actual;
                if(event==1&&i==0&&actual)++advanceOldAccepted;
                if(i>=2&&actual&&!same(probes[i],slot.ticket()))++wrongTicketAccepted;
            }
        }
    }
    Slot empty;assert(!empty.matchesRetained({},0));
    assert(advanceOldAccepted>0&&wrongTicketAccepted==0);
    std::printf("scenarios=%u checks=%u accepted=%u ordinaryAdvanceOld=%u wrongTicketAccepted=%u snapshot=%zu slot=%zu ticket=%zu\n",scenarios,checks,accepted,advanceOldAccepted,wrongTicketAccepted,sizeof(ThermalPoseSnapshot),sizeof(Slot),sizeof(PoseQualityTicket));
}
