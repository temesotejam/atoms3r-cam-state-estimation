#include "timed_visual_candidate.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace ase;
static RotationMapInput fixture(float tx,float ty,float tz){
    RotationMapInput in{};
    in.refStamp=100000;in.stamp=200000;in.epoch=9;
    in.fx=145;in.fy=152;in.cx=79.5f;in.cy=59.5f;in.count=16;
    const float rx=.002f,ry=-.003f,rz=.004f;
    for(unsigned i=0;i<16;++i){
        const float x=(int(i%4)-1.5f)*.22f,y=(int(i/4)-1.5f)*.17f;
        const float u=in.cx+in.fx*x,v=in.cy+in.fy*y;
        // Independent scalar equations, not the row builder.
        const float du=in.fx*(-x*y*rx+(1+x*x)*ry-y*rz+tx-x*tz);
        const float dv=in.fy*(-(1+y*y)*rx+x*y*ry+x*rz+ty-y*tz);
        in.points[i]={u,v,u+du,v+dv};
    }
    return in;
}
int main(){
    VisualQrScratch work{};
    for(unsigned k=0;k<100;++k){
        auto in=fixture(.001f*k,-.002f*k,.0005f*k);
        const auto r=visualCandidate(in,work);
        assert(r.status==VisualCandidateStatus::candidate&&r.qr.rank==3);
        assert(r.qr.tailDof==26&&r.qr.tailSsq>=0&&r.qr.tailSsq<.0001f);
        assert(r.refStamp==in.refStamp&&r.stamp==in.stamp&&r.epoch==in.epoch);
        for(unsigned j=0;j<r.qr.rank;++j){
            const auto& a=r.qr.row[j];
            const float expected=a[0]*.002f-a[1]*.003f+a[2]*.004f;
            assert(std::fabs(expected-a[3])<.002f);
        }
        assert(r.fresh(250000,9,50000)&&!r.fresh(250001,9,50000));
        assert(!r.fresh(199999,9,50000)&&!r.fresh(200000,10,50000));
    }
    auto in=fixture(0,0,0);
    in.points[0].mU+=1.f; // one-point model inconsistency, no gate yet
    const auto perturbed=visualCandidate(in,work);
    assert(perturbed.status==VisualCandidateStatus::candidate&&perturbed.qr.rank==3);
    assert(perturbed.qr.tailDof==26&&perturbed.qr.tailSsq>.01f);
    in=fixture(0,0,0);
    in.count=17;assert(visualCandidate(in,work).status==VisualCandidateStatus::invalid);
    in=fixture(0,0,0);in.stamp=in.refStamp;
    assert(visualCandidate(in,work).status==VisualCandidateStatus::invalid);
    in=fixture(0,0,0);in.stamp=in.refStamp+140001;
    assert(visualCandidate(in,work).status==VisualCandidateStatus::invalid);
    in=fixture(0,0,0);in.count=9;
    assert(visualCandidate(in,work).status==VisualCandidateStatus::spread);
    in=fixture(0,0,0);in.points[15].mU=std::numeric_limits<float>::quiet_NaN();
    assert(visualCandidate(in,work).status==VisualCandidateStatus::invalid);
    in=fixture(0,0,0);for(auto& p:in.points)p=in.points[0];
    assert(visualCandidate(in,work).status==VisualCandidateStatus::spread);
    std::printf("timed visual candidate: 100 synthetic translation cases + 1 inconsistent point + 6 rejection cases; sizeof=%zu scratch=%zu\n",sizeof(TimedVisualCandidate),sizeof(VisualQrScratch));
}
