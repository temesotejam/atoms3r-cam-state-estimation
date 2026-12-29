#include "clone_pose_use_transaction.hpp"
#include "clone_thermal_pose_snapshot.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>
using namespace ase;
using Slot=CloneThermalRetainedSlot<ThermalPoseSnapshot>;
using Tx=PoseUseTransaction<ThermalPoseSnapshot>;
static void store(Slot& s,uint64_t age,uint64_t thermal){
    auto t=s.ticket();
    ThermalPoseSnapshot p={t,{1,0,0,0},{2,1,0},t.sampleUs-10,t.sampleUs,age,thermal};
    assert(s.publish(t,&p,t.sampleUs)==RetainedPublish::stored);
}
static void mailboxRegression(){
    unsigned cases=0,accepted=0,advance=0,oldBox=0;
    const PoseExtrapolationBudget budget={.1f,2.f,.1f,1e-6f,20000};
    for(uint64_t t:{uint64_t{1000},uint64_t{1000000},UINT64_MAX-1000})
    for(int event=0;event<9;++event)
    for(int delta:{-1,0,1,20,60,61})
    for(uint64_t reserve:{uint64_t{0},uint64_t{1},uint64_t{20},uint64_t{60},uint64_t{61},UINT64_MAX}){
        ++cases;
        OwnerLifetimeCounter<> counter;auto owner=counter.issue();
        PoseUsePolicy<> policy(counter);assert(policy.replace(budget));
        Slot slot;assert(slot.initialize(1,1,t-1,true));
        assert(slot.advance(t,PoseThermalProvenance::fresh));store(slot,150,150);
        Tx::Capture c;assert(Tx::capture(slot,owner,policy,t,c));
        Tx::Prepared v;const uint64_t p=t+20,u=p+60;
        assert(Tx::prepare(c,p,u,v));
        Tx::Mailbox box;PoseUseCommit out{};out.useUs=42;
        assert(!Tx::consumeMailbox(slot,owner,policy,box,p,0,out)&&out.useUs==42);
        assert(Tx::commitMailbox(slot,owner,policy,v,p,box));
        switch(event){
        case 1:assert(slot.advance(t+1,PoseThermalProvenance::fresh));break;
        case 2:assert(slot.advance(t+1,PoseThermalProvenance::fresh));store(slot,150,150);break;
        case 3:assert(slot.gap());break;
        case 4:owner=counter.issue();break;
        case 5:assert(policy.replace(budget));break;
        case 6:policy.close();break;
        case 7:assert(slot.advance(t+1,PoseThermalProvenance::stale));break;
        case 8:assert(!Tx::commitMailbox(slot,owner,policy,v,u+1,box));break;
        }
        const uint64_t now=delta<0?p-1:p+uint64_t(delta);
        const bool expected=(event==0||event==1||event==8)&&delta>=0&&delta<=60&&
            reserve<=uint64_t(60-delta);
        const bool ok=Tx::consumeMailbox(slot,owner,policy,box,now,reserve,out);
        assert(ok==expected);
        if(ok){
            ++accepted;advance+=event==1;oldBox+=event==8;
            assert(out.useUs==p&&out.deadlineUs==u&&out.ticket.sampleUs==t);
            // Public output is only a copy, not an authorization token.
            out.useUs=0;
            assert(Tx::consumeMailbox(slot,owner,policy,box,now,reserve,out)&&out.useUs==p);
        }else assert(out.useUs==42);
    }
    std::printf("mailbox cases=%u accepted=%u advance=%u failedCommitOld=%u bytes=%zu\n",
        cases,accepted,advance,oldBox,sizeof(Tx::Mailbox));
}
int main(){
    mailboxRegression();
    unsigned cases=0,prepared=0,accepted=0,advance=0;
    const PoseExtrapolationBudget budget={.1f,2.f,.1f,1e-6f,20000};
    for(uint64_t t:{uint64_t{1000},uint64_t{1000000},UINT64_MAX-1000})
    for(uint64_t age:{uint64_t{30},uint64_t{80},uint64_t{150}})
    for(uint64_t thermal:{uint64_t{30},uint64_t{90},uint64_t{150}})
    for(uint64_t slack:{uint64_t{0},uint64_t{20},uint64_t{60}})
    for(int event=0;event<8;++event)
    for(int delta:{-1,0,1,20,60,61}){
        ++cases;
        OwnerLifetimeCounter<> counter;auto owner=counter.issue();
        PoseUsePolicy<> policy(counter);assert(policy.replace(budget));
        Slot slot;assert(slot.initialize(1,1,t-1,true));
        assert(slot.advance(t,PoseThermalProvenance::fresh));store(slot,age,thermal);
        Tx::Capture c;assert(Tx::capture(slot,owner,policy,t,c));
        Tx::Prepared v;const uint64_t p=t+20,u=p+slack;
        const bool ready=Tx::prepare(c,p,u,v);
        assert(ready==(u-t<=age&&u-t+10<=thermal));
        if(!ready)continue;
        ++prepared;
        switch(event){
        case 1:assert(slot.advance(t+1,PoseThermalProvenance::fresh));break;
        case 2:assert(slot.advance(t+1,PoseThermalProvenance::fresh));store(slot,age,thermal);break;
        case 3:assert(slot.gap());break;
        case 4:owner=counter.issue();break;
        case 5:assert(policy.replace(budget));break;
        case 6:policy.close();break;
        case 7:assert(slot.advance(t+1,PoseThermalProvenance::stale));break;
        }
        const uint64_t now=delta<0?p-1:p+uint64_t(delta);
        PoseUseCommit box{};box.useUs=42;
        const bool ok=Tx::commit(slot,owner,policy,v,now,box);
        assert(ok==((event==0||event==1)&&delta>=0&&uint64_t(delta)<=slack));
        if(ok){++accepted;advance+=event==1;assert(box.useUs==now&&box.deadlineUs==u);
            assert(box.prediction.targetUs==p&&box.ticket.sampleUs==t&&box.boundAtDeadline<=budget.allowed);}
        else assert(box.useUs==42);
    }
    std::printf("cases=%u prepared=%u accepted=%u advance=%u capture=%zu preparedBytes=%zu mailbox=%zu\n",
        cases,prepared,accepted,advance,sizeof(Tx::Capture),sizeof(Tx::Prepared),sizeof(PoseUseCommit));
}
