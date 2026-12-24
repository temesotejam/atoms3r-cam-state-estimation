#include "clone_pose_projection.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <limits>
#include <cstring>
using namespace ase;
static uint32_t state=98123;
static float randomAngle(){
    state=1664525u*state+1013904223u;
    return (float(state>>8)/16777216.f-.5f)*.8f;
}
static Quat axis(unsigned i,float a){
    Quat q={std::cos(a*.5f),0,0,0};
    if(i==0)q.x=std::sin(a*.5f);else if(i==1)q.y=std::sin(a*.5f);else q.z=std::sin(a*.5f);
    return q;
}
static Quat pose(){const auto a=axis(0,randomAngle());const auto b=axis(1,randomAngle());
    const auto c=axis(2,randomAngle());return rotMul(rotMul(a,b),c);}
static Quat neg(Quat q){return {-q.w,-q.x,-q.y,-q.z};}
int main(){
    unsigned compared=0;float maxDiff=0,maxGauge=0;
    for(unsigned i=0;i<600;++i){
        const auto q0=pose(),q1=pose(),ci=pose(),g=pose();
        CloneVisualLinearization l{},common{},sign{};
        assert(cloneBuildPoseLinearization(q0,q1,ci,l));
        assert(cloneBuildPoseLinearization(rotMul(g,q0),rotMul(g,q1),ci,common));
        assert(cloneBuildPoseLinearization(neg(q0),q1,neg(ci),sign));
        for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b){
            maxGauge=std::max(maxGauge,std::fabs(l.d[a][b]-common.d[a][b]));
            assert(std::fabs(l.d[a][b]-common.d[a][b])<2e-6f);
            assert(std::fabs(l.d[a][b]-sign.d[a][b])<2e-6f);
            assert(std::fabs(l.c[a][b]-sign.c[a][b])<2e-6f);
        }
        RotationPrediction old{},frozen{};
        assert(old.build(q0,q1,ci,145,141,79.5f,59.5f));
        assert(cloneBuildSnapshotPrediction(l,145,141,79.5f,59.5f,frozen));
        for(unsigned j=0;j<9;++j)assert(std::fabs(old.h[j]-frozen.h[j])<1e-4f);
        for(float u:{49.5f,79.5f,109.5f})for(float v:{39.5f,59.5f,79.5f}){
            float a,b,c,d;assert(old.project(u,v,a,b)==frozen.project(u,v,c,d));
            if(!old.project(u,v,a,b))continue;
            // Identical construction; relative tolerance near the image horizon.
            assert(std::fabs(a-c)<=1e-5f*std::max(1.f,std::fabs(a)));
            assert(std::fabs(b-d)<=1e-5f*std::max(1.f,std::fabs(b)));
            maxDiff=std::max(maxDiff,std::max(std::fabs(a-c),std::fabs(b-d)));++compared;
        }
        const auto before=l;
        assert(!cloneBuildPoseLinearization({0,0,0,0},q1,ci,l));
        assert(std::memcmp(&before,&l,sizeof(l))==0);
        assert(!cloneBuildSnapshotPrediction(l,0,141,79.5f,59.5f,frozen)&&!frozen.valid);
        assert(!cloneBuildSnapshotPrediction(l,std::numeric_limits<float>::infinity(),141,79.5f,59.5f,frozen)&&!frozen.valid);
        l.d[0][0]=2;
        assert(!cloneBuildSnapshotPrediction(l,145,141,79.5f,59.5f,frozen)&&!frozen.valid);
    }
    CloneVisualLinearization l{};
    const Quat id={1,0,0,0};
    assert(cloneBuildPoseLinearization(id,id,id,l));
    RotationPrediction frozen{},stale{};
    assert(cloneBuildSnapshotPrediction(l,145,145,79.5f,59.5f,frozen));
    assert(stale.build(axis(1,.01745329252f),id,id,145,145,79.5f,59.5f));
    float a,b,c,d;assert(frozen.project(79.5f,59.5f,a,b)&&stale.project(79.5f,59.5f,c,d));
    assert(std::fabs((c-a)-2.5309844f)<1e-3f);
    assert(compared>5000);
    std::printf("clone pose projection compared=%u max_pixel_diff=%g max_gauge=%g\n",compared,double(maxDiff),double(maxGauge));
}
