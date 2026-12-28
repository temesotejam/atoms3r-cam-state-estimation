#include "clone_pose_extrapolation.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace ase;
struct D {double w,x,y,z;};
D mul(D q,D r){return {q.w*r.w-q.x*r.x-q.y*r.y-q.z*r.z,q.w*r.x+q.x*r.w+q.y*r.z-q.z*r.y,q.w*r.y+q.y*r.w+q.z*r.x-q.x*r.z,q.w*r.z+q.z*r.w+q.x*r.y-q.y*r.x};}
D expv(double x,double y,double z){double a=std::sqrt(x*x+y*y+z*z),s=a?std::sin(a/2)/a:.5;return {std::cos(a/2),x*s,y*s,z*s};}
double err(D a,D b){D d=mul({a.w,-a.x,-a.y,-a.z},b);return 2*std::atan2(std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z),std::fabs(d.w));}
int main(){
    const double k=std::acos(-1.)/180.; const D qd=expv(.4,-.7,.2);
    const Quat q={float(qd.w),float(qd.x),float(qd.y),float(qd.z)};
    unsigned cases=0,accepted=0,rejected=0,checks=0; double maxError=0,maxSlack=0;
    auto ck=[&](bool v){++checks;assert(v);};
    for(unsigned age:{2500u,5000u,7500u,10000u,20000u})
    for(int rate:{0,100,500,1000}) for(int acc:{0,1000,5000,20000})
    for(int bias:{0,2,20}) for(int axis=0;axis<3;++axis){
        ++cases; double h=age*1e-6,ax=axis==0?1.:axis==1?-1.:0.,ay=axis==2?.6:0.,az=axis==2?.8:0.;
        D truth=qd; for(int i=0;i<256;++i){double t=h*(i+.5)/256.,dt=h/256.;truth=mul(truth,expv((rate+ax*acc*t)*k*dt,ay*acc*t*k*dt,az*acc*t*k*dt));}
        PoseExtrapolation out{}; Vec3 w={float(rate*k),float(bias*k),0};
        PoseExtrapolationBudget b={float(bias*k),float(acc*k),float(.25*k),2e-6f,10000};
        if(extrapolatePose(q,w,100000,100000,100000+age,3,b,out)){
            ++accepted;double e=err(truth,{out.q.w,out.q.x,out.q.y,out.q.z});
            ck(e<=out.addedBound+2e-7);ck(out.addedBound<=b.allowed);ck(out.sampleUs==100000&&out.targetUs==100000+age);
            if(e>maxError)maxError=e;
            if(out.addedBound-e>maxSlack)maxSlack=out.addedBound-e;
        }else{++rejected;ck(out.sampleUs==0&&out.targetUs==0);}
    }
    const PoseExtrapolationBudget b={0,0,.01f,2e-6f,10000}; const Vec3 w={1,0,0};
    PoseExtrapolation out{};ck(extrapolatePose(q,w,100,100,100,3,b,out));
    const float nan=std::numeric_limits<float>::quiet_NaN();
    ck(!extrapolatePose(q,w,100,101,100,3,b,out));ck(!extrapolatePose(q,w,100,100,99,3,b,out));
    ck(!extrapolatePose(q,w,100,100,10101,3,b,out));ck(!extrapolatePose(q,w,100,100,100,1,b,out));
    ck(!extrapolatePose(q,{nan,0,0},100,100,100,3,b,out));ck(!extrapolatePose({0,0,0,0},w,100,100,100,3,b,out));
    ck(!extrapolatePose(q,w,100,100,100,3,{nan,0,.01f,0,10000},out));
    ck(!extrapolatePose(q,w,100,100,100,3,{0,0,.01f,-1,10000},out));
    ck(!extrapolatePose(q,{100,0,0},100,100,10100,3,b,out));
    ck(out.sampleUs==100&&out.targetUs==100); // rejection leaves prior output unchanged; honor bool
    ck(extrapolatePose(q,w,UINT64_MAX-100,UINT64_MAX-100,UINT64_MAX,3,b,out));
    std::printf("cases=%u accepted=%u rejected=%u checks=%u maxErrorDeg=%.9f maxSlackDeg=%.9f sizeofBudget=%zu sizeofOutput=%zu\n",cases,accepted,rejected,checks,maxError/k,maxSlack/k,sizeof(b),sizeof(out));
}
