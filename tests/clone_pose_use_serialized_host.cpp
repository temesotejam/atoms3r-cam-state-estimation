#include "clone_pose_use_transaction.hpp"
#include "clone_thermal_pose_snapshot.hpp"
#include <cassert>
#include <condition_variable>
#include <cstdio>
#include <initializer_list>
#include <mutex>
#include <thread>
using namespace ase;
using Slot=CloneThermalRetainedSlot<ThermalPoseSnapshot>;
using Tx=PoseUseTransaction<ThermalPoseSnapshot>;
static const PoseExtrapolationBudget budget={.1f,2.f,.1f,1e-6f,20000};
static void store(Slot& s){
    const auto t=s.ticket();
    ThermalPoseSnapshot p={t,{1,0,0,0},{2,1,0},t.sampleUs-10,t.sampleUs,150,150};
    assert(s.publish(t,&p,t.sampleUs)==RetainedPublish::stored);
}
struct Result {bool fresh=false, stale=false;};
static Result run(uint64_t t,int phase,int event,uint64_t delay,uint64_t reserve){
    // One fixture per case, one boot counter, one shared serialization domain.
    // The CV is a HOST-only barrier, never an ESP critical-section operation.
    std::mutex m;
    std::condition_variable cv;
    int stage=0;
    OwnerLifetimeCounter<> counter;
    auto owner=counter.issue();
    PoseUsePolicy<> policy(counter);
    assert(policy.replace(budget));
    Slot slot;
    assert(slot.initialize(1,1,t-1,true));
    assert(slot.advance(t,PoseThermalProvenance::fresh));store(slot);
    const uint64_t p=t+20,u=p+60;
    uint64_t clock=p;
    Result result;
    std::thread consumer([&]{
        Tx::Capture c;
        {std::lock_guard<std::mutex> lock(m);assert(Tx::capture(slot,owner,policy,clock,c));}
        Tx::Prepared v;
        assert(Tx::prepare(c,p,u,v)); // heavy math outside serialization
        Tx::Mailbox initial;
        std::unique_lock<std::mutex> lock(m);
        if(phase==1)assert(Tx::commitMailbox(slot,owner,policy,v,clock,initial));
        const uint64_t cached=clock; // deliberately stale control input
        stage=1;cv.notify_one();
        cv.wait(lock,[&]{return stage==2;});
        // Sample the clock only AFTER re-acquiring the same lock.
        const uint64_t actual=clock;
        auto check=[&](uint64_t now){
            Tx::Mailbox box=initial;
            PoseUseCommit out{};out.useUs=42;
            if(phase==0&&!Tx::commitMailbox(slot,owner,policy,v,now,box))return false;
            const bool ok=Tx::consumeMailbox(slot,owner,policy,box,now,reserve,out);
            if(ok)assert(out.ticket.sampleUs==t&&out.deadlineUs==u);
            else assert(out.useUs==42);
            return ok;
        };
        result.fresh=check(actual);
        result.stale=check(cached); // intentional negative control, no real output
    });
    {
        std::unique_lock<std::mutex> lock(m);
        cv.wait(lock,[&]{return stage==1;});
        switch(event){
        case 1:assert(slot.advance(t+1,PoseThermalProvenance::fresh));break;
        case 2:assert(slot.gap());break;
        case 3:assert(policy.replace(budget));break;
        case 4:owner=counter.issue();break;
        case 5:assert(slot.advance(t+1,PoseThermalProvenance::fresh));store(slot);break;
        }
        clock=p+delay;stage=2;cv.notify_one();
    }
    consumer.join();
    return result;
}
int main(){
    unsigned cases=0,accepted=0,staleAccepted=0,staleWrong=0;
    for(uint64_t t:{uint64_t{1000},uint64_t{1000000},UINT64_MAX-1000})
    for(int phase=0;phase<2;++phase)
    for(int event=0;event<6;++event)
    for(uint64_t delay:{uint64_t{0},uint64_t{40},uint64_t{59},uint64_t{60},uint64_t{61}})
    for(uint64_t reserve:{uint64_t{0},uint64_t{1},uint64_t{20}}){
        const auto r=run(t,phase,event,delay,reserve);
        const bool expected=event<2&&delay+reserve<=60;
        assert(r.fresh==expected);
        assert(r.stale==(event<2));
        ++cases;accepted+=r.fresh;staleAccepted+=r.stale;staleWrong+=r.stale&&!expected;
    }
    assert(cases==540&&accepted==108&&staleAccepted==180&&staleWrong==72);
    std::printf("serialized cases=%u accepted=%u staleAccepted=%u staleWrong=%u mutexBytes=%zu\n",
        cases,accepted,staleAccepted,staleWrong,sizeof(std::mutex));
}
