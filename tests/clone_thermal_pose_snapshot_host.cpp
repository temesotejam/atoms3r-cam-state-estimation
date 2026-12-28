#include "clone_thermal_pose_snapshot.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace ase;
// Test-only unit quaternion step, not the production nominal kernel.
static bool step(Quat q,const float (&w)[3],float dt,Quat& out){
    PoseExtrapolation p{};
    const uint64_t du=static_cast<uint64_t>(dt*1e6f+.5f);
    if(!extrapolatePose(q,{w[0],w[1],w[2]},1,1,1+du,3,{0,0,1,0,20000},p))return false;
    out=p.q;return true;
}
int main(){
    unsigned cases=0,accepted=0,rejected=0;
    const uint64_t t=10000;
    const PoseExtrapolationBudget budget={0,0,1,0,20000};
    for(unsigned capture=0;capture<7;++capture)for(unsigned event=0;event<8;++event)
    for(uint64_t delay: {0ULL,99ULL,100ULL,101ULL,200ULL,201ULL}){
        ++cases;
        CloneThermalGyroHistory h; CloneThermalQualityLatch l;
        assert(h.reset(1));assert(l.initialize(1,1,t-100,true));
        assert(h.push(1,t-100,3,4,5,{t-100,{1,1,1}}));
        const ThermalBiasSample thermal=capture==1?ThermalBiasSample{t-100,{1,1,1}}:ThermalBiasSample{t,{2,2,2}};
        assert(h.push(1,t,3,4,5,thermal,capture==2));
        assert(l.advance(t,PoseThermalProvenance::fresh));
        auto ticket=l.ticket(); if(capture==3)++ticket.revision;
        if(capture==4)++ticket.sampleUs;
        const Vec3 bias=capture==5?Vec3{std::numeric_limits<float>::infinity(),0,0}:Vec3{.5f,.5f,.5f};
        ThermalPoseSnapshot s{};s.builtUs=77;
        const bool ok=buildThermalPoseSnapshot(h,l,ticket,t-100,{1,0,0,0},bias,
            capture==6?ThermalQuality::stale:ThermalQuality::none,t,100,200,100,step,s);
        const bool built=capture<=1;assert(ok==built);
        if(!ok){assert(s.builtUs==77);++rejected;continue;}
        assert(s.ticket.sampleUs==t&&s.builtUs==t&&s.observedUs==thermal.observed);
        assert(s.rate.x==3-thermal.b[0]-.5f&&s.rate.y==4-thermal.b[1]-.5f&&s.rate.z==5-thermal.b[2]-.5f);
        // 0: normal; 1: not yet published; 2: failed; 3: ordinary advance;
        // 4: gap; 5: close/rebase; 6: reanchor; 7: stale quality on advance.
        if(event!=1)assert(l.publish(ticket,event!=2));
        if(event==3)assert(l.advance(t+1,PoseThermalProvenance::fresh));
        if(event==4)assert(l.gap());
        if(event==5){assert(l.close());assert(l.rebase(2,2,t,true));}
        if(event==6)assert(l.anchor(PoseAnchorEvidence::full,true,t));
        if(event==7)assert(l.advance(t+1,PoseThermalProvenance::stale));
        TaggedPosePrediction p{};p.value.targetUs=77;
        const bool expected=event==0&&delay<=200&&t+delay-thermal.observed<=100;
        assert(predictThermalPoseSnapshot(l,s,t+delay,budget,p)==expected);
        if(expected){++accepted;assert(samePoseTicket(p.ticket,ticket));assert(p.value.targetUs==t+delay&&p.value.sampleUs==t);}
        else{++rejected;assert(p.value.targetUs==77);}
        assert(!thermalPoseSnapshotCurrent(l,s,t-1));
        if(event==0){auto small=budget;small.allowed=0;small.numericReserve=.001f;
            assert(!predictThermalPoseSnapshot(l,s,t,small,p));}
    }
    std::printf("cases=%u accepted=%u rejected=%u snapshot=%zu prediction=%zu\n",cases,accepted,rejected,sizeof(ThermalPoseSnapshot),sizeof(TaggedPosePrediction));
}
