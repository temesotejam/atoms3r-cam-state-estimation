#include "clone_pose_use_budget.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>
using namespace ase;
int main(){
    unsigned cases=0,issuedCount=0,accepted=0,naiveUnsafe=0,prevented=0,checks=0;
    double minMargin=1.;
    const uint64_t t=100000;
    for(float speed:{0.f,2.f,10.f})for(Vec3 axis: {Vec3{1,0,0},Vec3{0,-1,0},Vec3{.6f,0,.8f}})
    for(uint64_t h:{0ULL,1000ULL,5000ULL,10000ULL})for(uint64_t d:{0ULL,100ULL,1000ULL,5000ULL})
    for(float err:{0.f,.2f,1.f})for(float acc:{0.f,30.f,200.f})for(float allowed:{.003f,.02f,.2f})
    for(uint64_t age:{5000ULL,20000ULL}){
        ++cases;
        const Vec3 w{speed*axis.x,speed*axis.y,speed*axis.z};
        const PoseExtrapolationBudget old{.05f,5.f,allowed,.0001f,20000};
        const PoseExtrapolationBudget cur{err,acc,allowed,.0001f,age};
        PoseExtrapolation p{};
        if(!extrapolatePose({1,0,0,0},w,t,t,t+h,3,old,p))continue;
        ++issuedCount;
        float out=-1;
        const bool ok=poseUseBound(p,w,t,t+h+d,old,cur,out);
        if(ok)++accepted;else assert(out==-1);
        const double H=h*1e-6,D=d*1e-6,T=H+D;
        const double E=std::fmax(err,old.rateError),A=std::fmax(acc,old.acceleration);
        const double pred=2*std::atan2(double(p.q.x)*axis.x+double(p.q.y)*axis.y+double(p.q.z)*axis.z,p.q.w);
        const double naive=p.addedBound+D*(std::fabs(w.x)+std::fabs(w.y)+std::fabs(w.z)+E+A*(H+D/2));
        double worst=0;
        for(int se:{-1,1})for(int sa:{-1,1}){
            const double truth=(speed+se*E)*T+sa*A*T*T/2;
            const double error=std::fabs(truth-pred);
            worst=std::fmax(worst,error);++checks;
            if(ok){assert(error<=out+1e-7&&out<=allowed&&h+d<=age);minMargin=std::fmin(minMargin,out-error);}
        }
        if(h+d<=age&&naive<=allowed&&worst>allowed){++naiveUnsafe;assert(!ok);++prevented;}
        if(h+d>age)assert(!ok);
    }
    // A policy change with zero queue delay must still re-evaluate the old horizon.
    PoseExtrapolation p{};const Vec3 w{0,0,0};
    const PoseExtrapolationBudget old{0,0,.005f,.0001f,20000},cur{1,0,.005f,.0001f,20000};
    assert(extrapolatePose({1,0,0,0},w,t,t,t+10000,3,old,p));
    float out=-1;assert(!poseUseBound(p,w,t,t+10000,old,cur,out)&&out==-1);
    auto bad=cur;bad.rateError=std::numeric_limits<float>::quiet_NaN();
    assert(!poseUseBound(p,w,t,t+10000,old,bad,out)&&out==-1);
    assert(!poseUseBound(p,w,t+1,t+10000,old,old,out)&&out==-1);
    assert(!poseUseBound(p,w,t,t+9999,old,old,out)&&out==-1);
    const uint64_t edge=UINT64_MAX-10000;
    assert(extrapolatePose({1,0,0,0},w,edge,edge,UINT64_MAX,3,old,p));
    assert(poseUseBound(p,w,edge,UINT64_MAX,old,old,out));
    std::printf("cases=%u issued=%u accepted=%u truthChecks=%u naiveUnsafe=%u prevented=%u minMargin=%.9g budget=%zu output=%zu\n",
        cases,issuedCount,accepted,checks,naiveUnsafe,prevented,minMargin,sizeof(PoseExtrapolationBudget),sizeof(PoseExtrapolation));
}
