#include "clone_thermal_owner_lifetime.hpp"
#include "clone_thermal_retained_slot.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#ifndef ASE_POSE_SLOT_FIXTURE
#include "clone_thermal_pose_snapshot.hpp"
#else
// Shape-only fixture when full transitive dependencies are unavailable.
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
struct Completion {ThermalPoseSnapshot pose; bool valid;};
struct Gap {uint64_t sampleUs;};
static void setup(Slot& slot,uint64_t t){
    assert(slot.initialize(1,1,t-100,true));
    assert(slot.advance(t,PoseThermalProvenance::fresh));
}
static ThermalPoseSnapshot pose(const Slot& s,float rate,uint64_t age){
    auto t=s.ticket();return {t,{1,0,0,0},{rate,0,0},t.sampleUs,t.sampleUs,age,age};
}
int main(){
    unsigned cases=0,oldRejected=0,bareAliased=0,validStored=0,invalidated=0,gapRejected=0;
    for(uint64_t t:{1000ULL,10000ULL,1000000ULL})
    for(uint64_t age:{100ULL,200ULL,500ULL})
    for(unsigned event=0;event<3;++event) // old success, failure, independent gap
    for(unsigned pre=0;pre<2;++pre) // before current completion, or after prior sample retained
    for(unsigned lag:{0u,50u,101u,501u})
    for(unsigned repeat:{1u,3u}){
        ++cases;
        OwnerLifetimeCounter<> counter;const auto old=counter.issue(),current=counter.issue();
        Slot previous,bare,guarded;setup(previous,t);setup(bare,t);setup(guarded,t);
        if(pre){
            for(Slot* s:{&bare,&guarded}){auto p=pose(*s,2,age);assert(s->publish(p.ticket,&p,t)==RetainedPublish::stored);}
            assert(previous.advance(t+1,PoseThermalProvenance::fresh));
            assert(bare.advance(t+1,PoseThermalProvenance::fresh));
            assert(guarded.advance(t+1,PoseThermalProvenance::fresh));
        }
        auto p=pose(previous,9,age);const auto stamp=p.ticket.sampleUs;
        // Deliberately identical local tickets across owner lifetimes.
        const auto ck=guarded.ticket();assert(ck.epoch==p.ticket.epoch&&ck.revision==p.ticket.revision&&ck.generation==p.ticket.generation&&ck.sampleUs==stamp);
        auto stale=old.stamp(Completion{p,event==0});auto gap=old.stamp(Gap{stamp});
        unsigned calls=0;
        for(unsigned i=0;i<repeat;++i){
            if(event==2){
                assert(!gap.dispatch(current,[&](const Gap&){++calls;guarded.gap();}));++gapRejected;
            }else{
                assert(!stale.dispatch(current,[&](const Completion& c){++calls;guarded.publish(c.pose.ticket,c.valid?&c.pose:nullptr,stamp);}));++oldRejected;
            }
        }
        assert(calls==0);
        if(event==2){assert(bare.gap());++bareAliased;}
        else{assert(bare.publish(p.ticket,event==0?&p:nullptr,stamp)==(event==0?RetainedPublish::stored:RetainedPublish::invalidated));++bareAliased;}
        ThermalPoseSnapshot out{};out.rate.x=-1;
        assert(guarded.read(stamp,out)==bool(pre));assert(out.rate.x==(pre?2.f:-1.f));
        // Old failure cannot consume the current ticket; old gap cannot clear axes.
        auto fresh=pose(guarded,3,age);auto packet=current.stamp(Completion{fresh,true});
        auto result=RetainedPublish::rejected;
        assert(packet.dispatch(current,[&](const Completion& c){++calls;result=guarded.publish(c.pose.ticket,&c.pose,stamp+lag);}));
        assert(calls==1);
        const bool ok=lag<=age;
        assert(result==(ok?RetainedPublish::stored:RetainedPublish::invalidated));
        out.rate.x=-1;assert(guarded.read(stamp+lag,out)==ok);assert(out.rate.x==(ok?3.f:-1.f));
        if(ok){
            ++validStored;
            // The read copy must carry the originating owner; receiver output untouched on mismatch.
            auto copy=current.stamp(out);ThermalPoseSnapshot dst{};dst.rate.x=-5;
            assert(!copy.copyFor(old,dst)&&dst.rate.x==-5);
            assert(copy.copyFor(current,dst)&&dst.rate.x==3);
            // Identity alone is not an age or revocation check.
            assert(copy.matches(current));assert(!guarded.read(stamp+age+1,out));
        }else ++invalidated;
        // A real current-owner gap is still a barrier, not silently filtered.
        assert(current.stamp(Gap{stamp}).dispatch(current,[&](const Gap&){assert(guarded.gap());}));
        assert(!guarded.read(stamp+lag,out));
    }
    std::printf("cases=%u oldCompletionRejected=%u oldGapRejected=%u bareAliased=%u currentStored=%u currentInvalidated=%u snapshot=%zu envelope=%zu completion=%zu completionEnvelope=%zu slot=%zu\n",cases,oldRejected,gapRejected,bareAliased,validStored,invalidated,sizeof(ThermalPoseSnapshot),sizeof(OwnerLifetimeEnvelope<ThermalPoseSnapshot>),sizeof(Completion),sizeof(OwnerLifetimeEnvelope<Completion>),sizeof(Slot));
}
