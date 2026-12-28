#include "clone_thermal_retained_latch.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
int main(){
    unsigned cases=0,accepted=0,naiveResurrections=0;
    const uint64_t t=10000;
    for(unsigned event=0;event<14;++event)
    for(unsigned tag=0;tag<6;++tag)
    for(uint64_t now:{t-1,t,t+99,t+100,t+199,t+200,t+201,t+299,t+300,t+301})
    for(uint64_t age:{0ULL,100ULL,200ULL,300ULL}){
        CloneThermalRetainedLatch l;
        assert(!l.read({1,1,1,t},t,300));
        assert(l.initialize(1,1,t,true));
        const auto old=l.exact().ticket();
        assert(l.publish(old,true));
        assert(l.advance(t+100,PoseThermalProvenance::fresh));
        const auto next=l.exact().ticket();
        assert(l.exact().read(old,t+100,300,true)==0);
        switch(event){
            case 0: break; // normal pending
            case 1: assert(l.publish(next,false));break;
            case 2: assert(l.publish(next,false));assert(l.advance(t+200,PoseThermalProvenance::fresh));break;
            case 3: assert(l.publish(next,true));break;
            case 4: assert(!l.publish(old,false));break;
            case 5: assert(l.gap());break;
            case 6: assert(l.close());break;
            case 7: assert(l.close());assert(l.rebase(2,2,t+100,true));break;
            case 8: assert(l.anchor(PoseAnchorEvidence::full,true,t+100));break;
            case 9: assert(l.advance(t+200,PoseThermalProvenance::stale));break;
            case 10: assert(l.gap());assert(l.anchor(PoseAnchorEvidence::tilt,true,t+100));assert(l.publish(l.exact().ticket(),true));break;
            case 11: assert(l.publish(next,false));assert(l.advance(t+200,PoseThermalProvenance::fresh));assert(l.publish(l.exact().ticket(),true));break;
            case 12: assert(l.publish(next,true));assert(!l.publish(next,false));break;
            case 13: assert(!l.anchor(PoseAnchorEvidence::full,false,t+100));break;
        }
        auto candidate=old;
        if(tag==1)candidate=next;
        if(tag==2)candidate=l.exact().ticket();
        if(tag==3)++candidate.epoch;
        if(tag==4)++candidate.revision;
        if(tag==5)++candidate.generation;
        // Independent event-table oracle. Normal retention, newer replacement,
        // failure persistence and full recovery are separate cases.
        const bool oldExpected=(event==0||event==4)&&tag==0;
        const bool nextExpected=(event==3||event==12)&&(tag==1||tag==2);
        const bool recoveryExpected=event==11&&tag==2;
        const uint64_t latest=(event==2||event==9||event==11)?t+200:t+100;
        const uint64_t source=oldExpected?t:nextExpected?t+100:t+200;
        const bool expected=(oldExpected||nextExpected||recoveryExpected)&&age&&now>=latest&&now-source<=age;
        assert(l.read(candidate,now,age)==expected);
        ++cases;if(expected)++accepted;
        // A naive same-generation + age check cannot see the failure after
        // ordinary advance clears the exact latch's consumed/published state.
        if(event==2&&tag==0&&age&&now>=latest&&now-t<=age){
            const auto c=l.exact().ticket();
            assert(c.generation==old.generation&&c.revision==old.revision&&c.epoch==old.epoch);
            assert(!l.read(old,now,age));++naiveResurrections;
        }
    }
    std::printf("cases=%u accepted=%u naiveResurrections=%u base=%zu retained=%zu\n",cases,accepted,naiveResurrections,sizeof(CloneThermalQualityLatch),sizeof(CloneThermalRetainedLatch));
}
