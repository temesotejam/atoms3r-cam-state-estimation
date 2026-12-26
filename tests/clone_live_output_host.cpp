#include "clone_live_output.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <algorithm>
using namespace ase;
using S=CloneLiveStatus;
using H=GyroHistoryStatus;
struct DQ {double w,x,y,z;};
static DQ mul(DQ a,DQ b){
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
        a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
        a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
        a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
static DQ expq(double x,double y,double z){
    const double t=std::sqrt(x*x+y*y+z*z),s=t?std::sin(t*.5)/t:.5;
    return {std::cos(t*.5),s*x,s*y,s*z};
}
static double err(Quat a,DQ b){
    const DQ d=mul({a.w,-a.x,-a.y,-a.z},b);
    return 2*std::atan2(std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z),std::fabs(d.w));
}
static uint32_t rng=0x128cafe;
static uint32_t rnd(){rng=rng*1664525u+1013904223u;return rng;}
static float sym(float scale){return scale*(float(rnd()%20001)/10000.f-1.f);}
static void invalid(const CloneLiveOutput& v,S s,H h=H::ok){
    if(v.valid()||v.status!=s||v.historyStatus!=h)
        std::fprintf(stderr,"live invalid expected %d/%d got %d/%d\n",int(s),int(h),int(v.status),int(v.historyStatus));
    assert(!v.valid()&&v.status==s&&v.historyStatus==h);
    assert(!v.epoch&&!v.revision&&!v.anchorUs&&!v.sampleUs&&!v.ageUs);
    assert(v.q.w==0&&v.q.x==0&&v.q.y==0&&v.q.z==0);
}
int main(){
    const uint64_t base=uint64_t(1)<<55;
    double worst=0;
    unsigned changed=0;
    for(unsigned k=0;k<2400;++k){
        CloneGyroHistory h;CloneLifecycle clock;assert(h.reset(1)&&clock.reset(1));
        uint64_t t[24]={base};float w[24][3];
        for(unsigned i=0;i<24;++i){
            if(i)t[i]=t[i-1]+(k%2?2500:5000)+rnd()%401;
            for(unsigned j=0;j<3;++j)w[i][j]=sym(8.f);
            assert(h.push(1,t[i],w[i][0],w[i][1],w[i][2]));
        }
        const unsigned i=8+rnd()%15;
        const uint64_t start=t[i]+rnd()%(t[i+1]-t[i]),end=t[23];
        assert(clock.advance(start));
        DQ init=expq(sym(1.f),sym(1.f),sym(1.f));
        const Quat anchor={float(init.w),float(init.x),float(init.y),float(init.z)};
        const Vec3 b={sym(.05f),sym(.05f),sym(.05f)};
        const Vec3 b2={b.x+.10f,b.y-.12f,b.z+.08f};
        auto ref=[&](Vec3 bias){
            DQ q={anchor.w,anchor.x,anchor.y,anchor.z};
            const double norm=std::sqrt(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z);
            q={q.w/norm,q.x/norm,q.y/norm,q.z/norm};
            for(unsigned m=i;m<23;++m){
                const uint64_t lo=std::max(start,t[m]),hi=t[m+1];
                const double a=double((lo-t[m])+(hi-t[m]))/(2.*double(t[m+1]-t[m]));
                const double dt=double(hi-lo)*1e-6;
                const double x=((1-a)*w[m][0]+a*w[m+1][0]-bias.x)*dt;
                const double y=((1-a)*w[m][1]+a*w[m+1][1]-bias.y)*dt;
                const double z=((1-a)*w[m][2]+a*w[m+1][2]-bias.z)*dt;
                q=mul(q,expq(x,y,z));
            }
            return q;
        };
        const auto a=makeCloneLiveOutput(h,clock,anchor,b,0,end+123,6000,123);
        const auto c=makeCloneLiveOutput(h,clock,anchor,b2,1,end+123,6000,123);
        assert(a.valid()&&c.valid()&&a.epoch==1&&a.revision==0&&c.revision==1);
        assert(a.anchorUs==start&&a.sampleUs==end&&a.ageUs==123&&clock.time()==start);
        const double e=std::max(err(a.q,ref(b)),err(c.q,ref(b2)));
        worst=std::max(worst,e);assert(e<4e-6);
        if(err(a.q,ref(b2))>1e-5)++changed;
        // Repeating with no changes has no stateful cache or extra integration.
        const auto again=makeCloneLiveOutput(h,clock,anchor,b,0,end+124,6000,124);
        assert(again.valid()&&again.q.w==a.q.w&&again.q.x==a.q.x&&again.q.y==a.q.y&&again.q.z==a.q.z);
    }
    assert(changed>2000);
    CloneGyroHistory h;CloneLifecycle clock;
    const Quat q={1,0,0,0};const Vec3 b={0,0,0};
    assert(clock.reset(7)&&clock.advance(base));
    auto run=[&](uint64_t now,uint64_t gap=6000,uint64_t age=10000){
        return makeCloneLiveOutput(h,clock,q,b,9,now,gap,age);
    };
    invalid(run(base),S::history,H::epoch);
    assert(h.reset(7));invalid(run(base),S::history,H::count);
    assert(h.push(7,base,0,0,1));invalid(run(base),S::history,H::count);
    assert(h.push(7,base+5000,0,0,1));
    invalid(run(base+4999),S::invalid_time);
    invalid(run(base+15001),S::stale_sample);
    invalid(run(base+5000,0),S::invalid_time);
    invalid(run(base+5000,6000,0),S::invalid_time);
    assert(run(base+15000).valid()); // inclusive freshness boundary
    assert(h.push(7,base+10000,0,0,1,true));
    invalid(run(base+10000),S::history,H::gap);
    assert(clock.advance(base+10000));
    const auto zero=run(base+10000);assert(zero.valid()&&zero.q.w==1&&zero.sampleUs==base+10000);
    assert(h.push(7,base+15000,0,0,1));
    assert(h.push(7,base+20000,1000,0,0)); // later apply failure after one good step
    invalid(run(base+20000),S::history,H::apply_failed);
    assert(clock.time()==base+10000);
    const float nan=std::numeric_limits<float>::quiet_NaN();
    invalid(makeCloneLiveOutput(h,clock,{nan,0,0,0},b,9,base+20000,6000,10000),S::invalid_anchor);
    invalid(makeCloneLiveOutput(h,clock,q,{nan,0,0},9,base+20000,6000,10000),S::invalid_anchor);
    for(unsigned i=5;i<25;++i)assert(h.push(7,base+i*5000,0,0,0));
    invalid(run(base+120000),S::history,H::stale);
    assert(clock.advance(base+120001));
    invalid(run(base+120001),S::history,H::wait);
    assert(clock.time()==base+120001);
    // A real new IMU sample closes the anchor coverage gap without a reset.
    assert(h.push(7,base+125000,0,0,0));
    const auto recovered=run(base+125000);
    assert(recovered.valid()&&recovered.anchorUs==base+120001&&recovered.sampleUs==base+125000);
    assert(clock.time()==base+120001);
    std::printf("2400 replay pairs, bias change cases %u, max discrete double error %.9g rad, output %zu B\n",changed,worst,sizeof(CloneLiveOutput));
}
