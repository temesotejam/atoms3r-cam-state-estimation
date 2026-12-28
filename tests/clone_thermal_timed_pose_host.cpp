#include "clone_thermal_retained_pose.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
// Independent constant body-rate exponential; not production nominal kernel.
static bool exactStep(Quat q,const float (&w)[3],float dt,Quat& out){
    const double n=std::sqrt(double(w[0])*w[0]+double(w[1])*w[1]+double(w[2])*w[2]);
    const double c=std::cos(n*dt/2),s=n?std::sin(n*dt/2)/n:0;
    out={float(q.w*c-s*(q.x*w[0]+q.y*w[1]+q.z*w[2])),
        float(q.x*c+s*(q.w*w[0]+q.y*w[2]-q.z*w[1])),
        float(q.y*c+s*(q.w*w[1]+q.z*w[0]-q.x*w[2])),
        float(q.z*c+s*(q.w*w[2]+q.x*w[1]-q.y*w[0]))};
    return normalize(out);
}
int main(){
    const uint64_t t=10000;
    unsigned cases=0,stored=0,invalidated=0,late=0,clockRejected=0,steps=0;
    for(uint64_t lag:{0ULL,100ULL})for(uint64_t gyro:{100ULL,200ULL})
    for(uint64_t thermal:{100ULL,200ULL,300ULL})for(int beginOffset:{-1,0,50,101})
    for(int duration:{-1,0,1,50,100,201})for(unsigned event=0;event<5;++event){
        // event 0: normal; 1: broken last interval; 2: bad anchor;
        // 3: second nominal step fails; 4: stale anchor provenance.
        ++cases;
        CloneThermalGyroHistory h;ThermalPoseSlot slot;
        assert(h.reset(1));assert(slot.initialize(1,1,t-200,true));
        assert(h.push(1,t-200,3,4,5,{t-200,{1,1,1}}));
        assert(h.push(1,t-100,3,4,5,{t-100,{1,1,1}}));
        assert(h.push(1,t,3,4,5,{t-lag,{1,1,1}},event==1));
        assert(slot.advance(t,PoseThermalProvenance::fresh));
        const auto ticket=slot.ticket();
        const int64_t begin=int64_t(t)+beginOffset,end=begin+duration;
        unsigned clocks=0,stepCalls=0;
        const auto clock=[&](){return clocks++==0?begin:end;};
        const auto step=[&](Quat q,const float (&w)[3],float dt,Quat& out){
            ++stepCalls;assert(w[0]==1.5f&&w[1]==2.5f&&w[2]==3.5f);
            return !(event==3&&stepCalls==2)&&exactStep(q,w,dt,out);
        };
        const auto publish=[&](PoseQualityTicket tk){
            return buildAndPublishTimedRetainedThermalPose(slot,h,tk,t-200,
                event==2?Quat{0,0,0,0}:Quat{1,0,0,0},{.5f,.5f,.5f},
                event==4?ThermalQuality::stale:ThermalQuality::none,
                100,gyro,thermal,clock,step);
        };
        const bool beginValid=beginOffset>=0;
        const bool replay=beginValid&&uint64_t(beginOffset)<=gyro&&thermal>=100&&event!=1&&event!=2&&event!=4;
        const bool candidate=replay&&event==0&&lag+uint64_t(beginOffset)<=thermal;
        const bool success=candidate&&duration>=0&&uint64_t(end-int64_t(t))<=gyro&&
            lag+uint64_t(end-int64_t(t))<=thermal;
        const auto result=publish(ticket);
        assert(result==(success?RetainedPublish::stored:RetainedPublish::invalidated));
        assert(clocks==(beginValid?2u:1u));assert(stepCalls==(replay?2u:0u));
        steps+=stepCalls;
        if(candidate&&!success&&duration>=0)++late;
        if(candidate&&duration<0)++clockRejected;
        ThermalPoseSnapshot s{};s.builtUs=77;
        if(success){
            ++stored;
            assert(slot.read(uint64_t(end),s));assert(s.builtUs==uint64_t(end));
            assert(s.ticket.sampleUs==t&&s.observedUs==t-lag&&samePoseTicket(s.ticket,ticket));
            if(end>int64_t(t)){ThermalPoseSnapshot early{};assert(!slot.read(uint64_t(end-1),early));}
            const float w[3]={1.5f,2.5f,3.5f};Quat q{};
            assert(exactStep({1,0,0,0},w,.0002f,q));
            assert(std::fabs(s.q.x-q.x)<1e-7f&&std::fabs(s.q.y-q.y)<1e-7f&&std::fabs(s.q.z-q.z)<1e-7f);
            assert(s.rate.x==w[0]&&s.rate.y==w[1]&&s.rate.z==w[2]);
            TaggedPosePrediction p{};
            assert(predictRetainedThermalPose(slot,uint64_t(end),{0,0,1,0,20000},p));
            assert(p.value.targetUs==uint64_t(end)&&p.value.sampleUs==t);
        }else{
            ++invalidated;assert(!slot.read(t+50,s)&&s.builtUs==77);
        }
        clocks=stepCalls=0;
        assert(publish(ticket)==RetainedPublish::rejected&&clocks==0&&stepCalls==0);
        // A later ordinary sample must not resurrect a failed completion.
        assert(h.push(1,t+1,3,4,5,{t-lag,{1,1,1}}));
        assert(slot.advance(t+1,PoseThermalProvenance::fresh));
        assert(publish(ticket)==RetainedPublish::rejected&&clocks==0&&stepCalls==0);
        const uint64_t now=success&&end>int64_t(t)?uint64_t(end):t+1;
        const bool retained=success&&now-t<=gyro&&now-(t-lag)<=thermal;
        assert(slot.read(now,s)==retained);
    }
    std::printf("cases=%u stored=%u invalidated=%u late=%u clockRejected=%u steps=%u slot=%zu snapshot=%zu history=%zu\n",
        cases,stored,invalidated,late,clockRejected,steps,sizeof(ThermalPoseSlot),sizeof(ThermalPoseSnapshot),sizeof(CloneThermalGyroHistory));
}
