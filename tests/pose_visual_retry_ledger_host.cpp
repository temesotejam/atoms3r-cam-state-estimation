#include "pose_visual_retry_ledger.hpp"
#include <cassert>
#include <cstdio>
using L=ase::PoseVisualRetryLedger;
int main(){
    unsigned cases=0, accepted=0, unknown=0;
    const L::Work outcomes[]={L::Work::success,L::Work::transient,L::Work::quality};
    const L::Outcome acks[]={L::Outcome::applied,L::Outcome::not_applied,L::Outcome::unknown};
    for(auto a:outcomes)for(auto b:outcomes)for(auto ack:acks)
    for(unsigned permit=0;permit<2;++permit)for(unsigned late=0;late<2;++late)
    for(unsigned next=0;next<2;++next){
        L l;assert(l.open(1,1,10,20,100,300));
        auto x=l.reserve(0,true,20,100,300,1),y=l.reserve(1,true,20,100,300,1);
        assert(x.attempt==1&&y.attempt==1&&!l.close());
        assert(!l.reserve(0,true,20,100,300,1).attempt);
        assert(l.finish(x,a)&&l.finish(y,b)&&!l.finish(x,a));
        bool apply=a==L::Work::success&&b==L::Work::success&&permit&&!late;
        assert(l.beginApply(permit,late?100:30,100,300)==apply);
        if(apply){assert(!l.close()&&!l.ack(2,1,ack));assert(l.ack(1,1,ack)&&!l.ack(1,1,ack));}
        const bool applied=apply&&ack==L::Outcome::applied;
        const bool ambiguous=apply&&ack==L::Outcome::unknown;
        accepted+=applied;unknown+=ambiguous;
        assert(l.lastApplied()==(applied?1u:0u));assert(l.lastAppliedStamp()==(applied?10u:0u));
        assert(l.close());
        bool eligible=next||(!applied&&!ambiguous&&a!=L::Work::quality&&b!=L::Work::quality);
        assert(l.open(2,next?2:1,next?110:10,120,200,300)==eligible);
        if(eligible){
            auto p=l.reserve(0,true,120,200,300,1),q=l.reserve(1,true,120,200,300,1);
            assert(p.attempt==(next?1u:2u)&&q.attempt==(next?1u:2u));
            assert(!l.finish(x,L::Work::success));
            assert(l.finish(p,L::Work::transient)&&l.finish(q,L::Work::transient));
            assert(l.close());
            assert(l.open(3,next?2:1,next?110:10,210,300,300)==bool(next));
        }
        ++cases;
    }
    L l;assert(l.open(1,1,10,20,100,300));
    assert(!l.reserve(0,true,20,101,300,1).attempt);
    assert(!l.reserve(0,false,20,100,300,1).attempt);
    assert(!l.reserve(0,true,20,100,300,80).attempt);
    auto t=l.reserve(0,true,20,100,300,79);assert(t.attempt==1);
    assert(l.finish(t,L::Work::transient));
    auto t2=l.reserve(0,true,20,100,300,1);assert(t2.attempt==2);
    assert(!l.finish(t,L::Work::success)&&l.finish(t2,L::Work::transient));
    assert(l.close()&&!l.open(2,1,10,110,200,300));
    assert(!l.open(2,2,9,110,200,300));
    assert(l.open(2,2,100,110,200,300));
    std::printf("PASS cases=%u applied=%u ambiguous=%u ledger=%zu ticket=%zu\n",cases,accepted,unknown,sizeof(L),sizeof(L::Ticket));
}
