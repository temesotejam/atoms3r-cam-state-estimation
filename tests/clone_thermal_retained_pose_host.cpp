#include "clone_thermal_retained_pose.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
// Independent exact constant-body-rate step, not the production nominal kernel.
static bool step(Quat q,const float (&w)[3],float dt,Quat& out){
    const double n=std::sqrt(double(w[0])*w[0]+double(w[1])*w[1]+double(w[2])*w[2]);
    const double c=std::cos(n*dt/2),s=n?std::sin(n*dt/2)/n:0;
    out={float(q.w*c-s*(q.x*w[0]+q.y*w[1]+q.z*w[2])),
        float(q.x*c+s*(q.w*w[0]+q.y*w[2]-q.z*w[1])),
        float(q.y*c+s*(q.w*w[1]+q.z*w[0]-q.x*w[2])),
        float(q.z*c+s*(q.w*w[2]+q.x*w[1]-q.y*w[0]))};
    return normalize(out);
}
int main(){
    unsigned cases=0,built=0,reads=0,predictions=0,retained=0,budgetReject=0;
    const uint64_t t=10000;
    for(uint64_t lag:{0ULL,50ULL,100ULL})for(uint64_t gyro:{100ULL,200ULL})
    for(uint64_t thermal:{100ULL,300ULL})for(uint64_t buildDelay:{0ULL,5ULL})
    for(unsigned event=0;event<10;++event)
    for(uint64_t delay:{0ULL,5ULL,50ULL,99ULL,100ULL,101ULL,200ULL,201ULL,300ULL,301ULL}){
        ++cases;
        CloneThermalGyroHistory h;ThermalPoseSlot slot;
        assert(h.reset(1));assert(slot.initialize(1,1,t-100,true));
        assert(h.push(1,t-100,3,4,5,{t-100,{1,1,1}}));
        assert(h.push(1,t,3,4,5,{t-lag,{1,1,1}}));
        assert(slot.advance(t,PoseThermalProvenance::fresh));
        const auto ticket=slot.ticket();
        const auto publish=[&](PoseQualityTicket tk,uint64_t when,Quat q){
            return buildAndPublishRetainedThermalPose(slot,h,tk,t-100,q,{.5f,.5f,.5f},
                ThermalQuality::none,when,100,gyro,thermal,step);
        };
        const bool valid=lag+buildDelay<=thermal;
        assert(publish(ticket,t+buildDelay,{1,0,0,0})==
            (valid?RetainedPublish::stored:RetainedPublish::invalidated));
        if(valid)++built;
        // Normal advance; failed new completion; gap; rebase; old attempt;
        // duplicate; stale provenance; reanchor; or prediction-only failure.
        if(event==1||event==2||event==5||event==7){
            assert(h.push(1,t+1,3,4,5,{t-lag,{1,1,1}}));
            assert(slot.advance(t+1,event==7?PoseThermalProvenance::stale:PoseThermalProvenance::fresh));
        }
        if(event==2)assert(publish(slot.ticket(),t+buildDelay+1,{0,0,0,0})==RetainedPublish::invalidated);
        if(event==3)assert(slot.gap());
        if(event==4){assert(slot.close());assert(slot.rebase(2,2,t,true));}
        if(event==5)assert(publish(ticket,t+buildDelay+1,{0,0,0,0})==RetainedPublish::rejected);
        if(event==6)assert(publish(ticket,t+buildDelay,{0,0,0,0})==RetainedPublish::rejected);
        if(event==8)assert(slot.anchor(PoseAnchorEvidence::full,true,t));
        const uint64_t now=t+delay;
        const bool expected=valid&&(event==0||event==1||event==5||event==6||event==9)&&
            delay>=buildDelay&&((event!=1&&event!=5)||delay>=1)&&delay<=gyro&&lag+delay<=thermal;
        ThermalPoseSnapshot s{};s.builtUs=77;
        assert(slot.read(now,s)==expected);
        if(expected){++reads;assert(samePoseTicket(s.ticket,ticket));assert(s.observedUs==t-lag);
            assert(s.rate.x==1.5f&&s.rate.y==2.5f&&s.rate.z==3.5f);
            Quat exact{};const float w[3]={1.5f,2.5f,3.5f};assert(step({1,0,0,0},w,.0001f,exact));
            assert(std::fabs(s.q.x-exact.x)<1e-7f&&std::fabs(s.q.y-exact.y)<1e-7f&&std::fabs(s.q.z-exact.z)<1e-7f);
        }else assert(s.builtUs==77);
        PoseExtrapolationBudget b={0,0,1,0,20000};
        if(event==9){b.allowed=0;b.numericReserve=.001f;}
        TaggedPosePrediction p{};p.value.targetUs=77;
        const bool pred=expected&&event!=9;
        assert(predictRetainedThermalPose(slot,now,b,p)==pred);
        if(pred){++predictions;assert(samePoseTicket(p.ticket,ticket));assert(p.value.targetUs==now&&p.value.sampleUs==t);
            const float w[3]={1.5f,2.5f,3.5f};Quat exact{};assert(step(s.q,w,float(delay)*1e-6f,exact));
            assert(std::fabs(p.value.q.x-exact.x)<1e-7f&&std::fabs(p.value.q.y-exact.y)<1e-7f&&std::fabs(p.value.q.z-exact.z)<1e-7f);
            if(event==1||event==5)++retained;
        }else{assert(p.value.targetUs==77);if(expected){++budgetReject;assert(slot.read(now,s));}}
    }
    std::printf("cases=%u built=%u reads=%u predictions=%u retained=%u budgetReject=%u slot=%zu snapshot=%zu prediction=%zu\n",
        cases,built,reads,predictions,retained,budgetReject,sizeof(ThermalPoseSlot),sizeof(ThermalPoseSnapshot),sizeof(TaggedPosePrediction));
}
