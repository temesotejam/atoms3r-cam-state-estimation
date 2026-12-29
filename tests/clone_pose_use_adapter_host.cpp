#include "clone_pose_use_serialized.hpp"
#include "clone_thermal_pose_snapshot.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
using Slot=CloneThermalRetainedSlot<ThermalPoseSnapshot>;
using Tx=PoseUseTransaction<ThermalPoseSnapshot>;
struct Lock {
    bool held=false;
    unsigned enters=0,exits=0,reads=0;
    int64_t now=0,onAcquire=0;
    void lock(){assert(!held);held=true;++enters;now=onAcquire;}
    void unlock(){assert(held);held=false;++exits;}
};
struct Clock {
    Lock& l;
    int64_t operator()(){assert(l.held);++l.reads;return l.now;}
};
static const PoseExtrapolationBudget budget={.1f,2.f,.1f,1e-6f,20000};
static void store(Slot& s){
    const auto t=s.ticket();
    ThermalPoseSnapshot p={t,{1,0,0,0},{2,1,0},t.sampleUs-10,t.sampleUs,150,150};
    assert(s.publish(t,&p,t.sampleUs)==RetainedPublish::stored);
}
int main(){
    unsigned cases=0,accepted=0,negative=0,calls=0;
    for(int64_t t:{int64_t(1000),int64_t(1000000),INT64_MAX-1000})
    for(int phase=0;phase<2;++phase)
    for(int event=0;event<6;++event)
    for(int64_t delay:{int64_t(-1),int64_t(0),int64_t(40),int64_t(59),int64_t(60),int64_t(61)})
    for(uint64_t reserve:{uint64_t(0),uint64_t(1),uint64_t(20)}){
        Lock l;Clock clock{l};OwnerLifetimeCounter<> counter;
        auto owner=counter.issue();PoseUsePolicy<> policy(counter);assert(policy.replace(budget));
        Slot slot;assert(slot.initialize(1,1,t-1,true));
        assert(slot.advance(t,PoseThermalProvenance::fresh));store(slot);
        Tx::Mailbox box;
        PoseUseSerialized<ThermalPoseSnapshot,Lock,Clock> api(l,clock,slot,owner,policy,box);
        const uint64_t p=uint64_t(t)+20,u=p+60;
        Tx::Capture c;Tx::Prepared v;
        l.onAcquire=p;assert(api.capture(c));assert(!l.held);
        assert(Tx::prepare(c,p,u,v));
        if(phase==1)assert(api.commit(v));
        // Simulated producer, same lock. No producer clock read here.
        l.lock();
        switch(event){
        case 1:assert(slot.advance(t+1,PoseThermalProvenance::fresh));break;
        case 2:assert(slot.gap());break;
        case 3:assert(policy.replace(budget));break;
        case 4:owner=counter.issue();break;
        case 5:assert(slot.advance(t+1,PoseThermalProvenance::fresh));store(slot);break;
        }
        l.unlock();
        // Clock before lock is deliberately still p. Acquisition advances it.
        l.onAcquire=delay<0?-1:int64_t(p)+delay;
        assert(l.now==int64_t(p));
        bool ok=true;
        if(phase==0)ok=api.commit(v);
        PoseUseCommit out{};out.useUs=42;
        if(ok)ok=api.consume(reserve,out);
        const bool expected=delay>=0&&event<2&&uint64_t(delay)+reserve<=60;
        assert(ok==expected);
        if(ok)assert(out.ticket.sampleUs==uint64_t(t)&&out.deadlineUs==u);
        else assert(out.useUs==42);
        assert(!l.held&&l.enters==l.exits&&l.reads+1==l.enters);
        ++cases;accepted+=ok;negative+=delay<0;calls+=l.reads;
    }
    // Negative clock at capture must also release the lock.
    Lock l;Clock clock{l};OwnerLifetimeCounter<> counter;
    auto owner=counter.issue();PoseUsePolicy<> policy(counter);Slot slot;Tx::Mailbox box;
    PoseUseSerialized<ThermalPoseSnapshot,Lock,Clock> api(l,clock,slot,owner,policy,box);
    Tx::Capture c;l.onAcquire=-1;assert(!api.capture(c));assert(!l.held&&l.enters==1&&l.exits==1&&l.reads==1);
    assert(cases==648&&accepted==108&&negative==108);
    std::printf("adapter cases=%u accepted=%u negative-clock=%u clockReads=%u hostAdapterBytes=%zu\n",cases,accepted,negative,calls+1,sizeof(api));
}
