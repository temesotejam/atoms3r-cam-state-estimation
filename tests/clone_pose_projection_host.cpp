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
            float a=-123.f,b=-456.f,c=-123.f,d=-456.f;
            const bool oldOk=old.project(u,v,a,b),frozenOk=frozen.project(u,v,c,d);
            assert(oldOk==frozenOk);
            if(!oldOk||!frozenOk){
                assert(a==-123.f&&b==-456.f&&c==-123.f&&d==-456.f);
                continue;
            }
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
    float a=0,b=0,c=0,d=0;assert(frozen.project(79.5f,59.5f,a,b)&&stale.project(79.5f,59.5f,c,d));
    assert(std::fabs((c-a)-2.5309844f)<1e-3f);
    // Independent double pinhole reference at the image centre. Use exact
    // known y rotations; reject rays behind the camera and near the horizon.
    unsigned forward=0,rejected=0,patchRejected=0;
    double maxRelative=0;
    for(int deg=-180;deg<=180;++deg){
        const double t=deg*3.14159265358979323846/180.;
        assert(cloneBuildPoseLinearization(axis(1,float(t)),id,id,l));
        assert(cloneBuildSnapshotPrediction(l,145,145,79.5f,59.5f,frozen));
        float u=-123.f,v=-456.f;
        const bool ok=frozen.project(79.5f,59.5f,u,v);
        if(std::cos(t)<=1e-6){
            assert(!ok&&u==-123.f&&v==-456.f);++rejected;
        }else{
            assert(ok);
            const double expected=79.5+145*std::tan(t);
            const double err=std::fabs(double(u)-expected)/std::max(1.,std::fabs(expected));
            maxRelative=std::max(maxRelative,err);
            assert(err<2e-4&&std::fabs(v-59.5f)<.002f);++forward;
        }
        int x=-1,y=-1;
        const bool patchOk=frozen.patch(76,56,160,120,x,y);
        if(!patchOk){assert(x==-1&&y==-1);++patchRejected;}
        else assert(x>=0&&x<=152&&y>=0&&y<=112);
    }
    assert(forward==179&&rejected==182);
    std::printf("wide rotation forward=%u rejected=%u patch_rejected=%u max_relative=%g\n",forward,rejected,patchRejected,maxRelative);
    assert(compared>5000);
    std::printf("clone pose projection compared=%u max_pixel_diff=%g max_gauge=%g\n",compared,double(maxDiff),double(maxGauge));
}
