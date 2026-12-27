#include "clone_thermal_live_output.hpp"
#include <cassert>
#include <cstdio>
using namespace ase;
using Q=ThermalQuality;using S=ThermalLiveStatus;using H=ThermalHistoryStatus;
// Independent exact exponential reference, not the production nominal kernel.
static bool step(Quat q,const float (&w)[3],float dt,Quat& o){
    const double x=w[0]*double(dt),y=w[1]*double(dt),z=w[2]*double(dt);
    const double a=std::sqrt(x*x+y*y+z*z),s=a?std::sin(a/2)/a:.5,c=std::cos(a/2);
    if(!(a<=1))return false;
    o={float(q.w*c-s*(q.x*x+q.y*y+q.z*z)),float(q.x*c+s*(q.w*x+q.y*z-q.z*y)),
       float(q.y*c+s*(q.w*y+q.z*x-q.x*z)),float(q.z*c+s*(q.w*z+q.x*y-q.y*x))};return normalize(o);
}
static void invalid(const ThermalLiveOutput& o){assert(!o.valid()&&!o.epoch&&!o.revision&&!o.anchorUs&&!o.sampleUs&&!o.ageUs&&!o.q.w&&!o.q.x&&!o.q.y&&!o.q.z);}
int main(){
    const uint64_t t=uint64_t(1)<<55;const Quat id={1,0,0,0};const Vec3 b={.125f,0,0};
    unsigned checked=0;double worst=0;
    for(unsigned jump=1;jump<=14;++jump)for(unsigned start=0;start<=15;++start)
    for(unsigned aq=0;aq<4;++aq)for(unsigned strict=0;strict<2;++strict){
        CloneThermalGyroHistory h;assert(h.reset(1));
        for(unsigned i=0;i<16;++i){const bool newer=i>=jump;
            assert(h.push(1,t+i*5000,.5f,0,0,{newer?t+jump*5000:t,{newer?.25f:0.f,0,0}}));}
        const Q anchor=static_cast<Q>(aq);const uint64_t end=t+75000,lo=t+start*5000;
        // Last interval may be fresh if jump is close enough to the end.
        Q expected=Q::none;double angle=0;
        for(unsigned i=start;i<15;++i){const unsigned obs=i>=jump?jump:0;
            expected=worstThermalQuality(expected,(i+1-obs)*5000<=20000?Q::fresh:Q::stale);
            angle+=(.5-.125-(i>=jump?.25:0))*.005;}
        expected=worstThermalQuality(expected,anchor);
        unsigned calls=0;auto run=[&](Quat q,const float (&w)[3],float dt,Quat& o){++calls;return step(q,w,dt,o);};
        const auto o=makeCloneThermalLiveOutput(h,1,lo,id,b,9,end+100,7500,1000,20000,anchor,strict,run);
        if(strict&&degradedThermalQuality(expected)){invalid(o);assert(o.status==S::temperature&&!calls);}
        else{assert(o.valid()&&o.quality==expected&&o.sampleUs==end&&o.ageUs==100&&o.revision==9&&calls==15-start);
            const double err=std::fabs(2*std::atan2(double(o.q.x),double(o.q.w))-angle);if(err>worst)worst=err;assert(err<1e-6);}
        ++checked;
    }
    CloneThermalGyroHistory h;assert(h.reset(1));uint64_t stamp=123;
    assert(h.latestTime(1,stamp)==H::count&&stamp==123);
    assert(h.push(1,t,.5f,0,0,{0,{0,0,0}}));
    assert(h.push(1,t+5000,.5f,0,0,{t+5000,{.25f,0,0}}));
    auto run=[&](uint64_t e,uint64_t a,uint64_t now,Q q,bool strict){return makeCloneThermalLiveOutput(h,e,a,id,b,9,now,7500,1000,20000,q,strict,step);};
    auto o=run(1,t,t+5000,Q::none,false);assert(o.valid()&&o.quality==Q::missing);
    o=run(1,t,t+5000,Q::none,true);invalid(o);assert(o.status==S::temperature);
    assert(h.push(1,t+10000,.5f,0,0,{t+5000,{.25f,0,0}}));
    o=run(1,t+5000,t+10000,Q::missing,false);assert(o.valid()&&o.quality==Q::missing);
    o=run(1,t+5000,t+10000,Q::none,true);assert(o.valid()&&o.quality==Q::fresh);
    o=run(1,t+10000,t+10000,Q::stale,true);invalid(o);assert(o.status==S::temperature);
    o=run(1,t+10000,t+10000,Q::none,true);assert(o.valid()&&o.quality==Q::none);
    o=run(1,t,t+11001,Q::none,false);invalid(o);assert(o.status==S::stale_sample);
    o=run(1,t+10001,t+10001,Q::none,false);invalid(o);assert(o.historyStatus==H::wait);
    o=run(2,t,t+10000,Q::none,false);invalid(o);assert(o.historyStatus==H::epoch);
    unsigned calls=0;auto fail=[&](Quat q,const float (&w)[3],float dt,Quat& v){return ++calls!=2&&step(q,w,dt,v);};
    o=makeCloneThermalLiveOutput(h,1,t,id,b,9,t+10000,7500,1000,20000,Q::none,false,fail);
    invalid(o);assert(o.historyStatus==H::apply_failed&&calls==2);
    assert(h.push(1,t+15000,.5f,0,0,{t+5000,{.25f,0,0}},true));
    o=run(1,t,t+15000,Q::none,false);invalid(o);assert(o.historyStatus==H::gap);
    assert(h.reset(2));o=run(1,t,t+15000,Q::none,false);invalid(o);assert(o.historyStatus==H::epoch);
    std::printf("%u matrix cases, boundary/failure checks PASS, max angle error %.9g rad, output %zu B, history %zu B\n",checked,worst,sizeof(ThermalLiveOutput),sizeof(CloneThermalGyroHistory));
}
