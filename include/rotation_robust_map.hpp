#pragma once
#include "rotation_map_observation.hpp"
namespace ase {
// Diagnostic only: selected-point posterior is conditional on data-dependent
// selection, not a calibrated covariance or independent visual measurement.
struct RobustRotationMapResult {
    RotationMapObservation observation;
    uint16_t selectedMask; // input order; selection, not a validity flag
    unsigned fitAttempts; // includes the final unweighted MAP attempt
};
namespace robust_rotation_map_detail {
inline float residual(const RotationMapPoint& p,const float (&a)[2][6],
                      const float (&w)[6]) {
    float b[2]={p.mU-p.u,p.mV-p.v};
    for(unsigned k=0;k<2;++k)for(unsigned j=0;j<6;++j)b[k]-=a[k][j]*w[j];
    return std::sqrt(b[0]*b[0]+b[1]*b[1]);
}
// Stream rows; no dynamic allocation or stored Jacobian. Both pixel rows
// receive the same Huber weight. Prior is never robustified.
inline bool fit(const RotationMapInput& in,float (&w)[6],bool weighted) {
    using namespace rotation_map_detail;
    const float prior=.12f*3.14159265358979323846f/180.f;
    float h[6][6]={},rhs[6]={};
    for(unsigned i=0;i<in.count;++i){
        const auto& p=in.points[i];
        float a[2][6];rows((p.u-in.cx)/in.fx,(p.v-in.cy)/in.fy,in.fx,in.fy,a);
        float weight=1.f;
        if(weighted){
            const float e=residual(p,a,w);
            if(!finite(e))return false;
            if(e>.8f)weight=.8f/e;
        }
        const float b[2]={p.mU-p.u,p.mV-p.v};
        for(unsigned k=0;k<2;++k)for(unsigned j=0;j<6;++j){
            const float v=12.f*weight*a[k][j];
            rhs[j]+=v*b[k];
            for(unsigned l=0;l<=j;++l)h[j][l]+=v*a[k][l];
        }
    }
    for(unsigned i=0;i<3;++i)h[i][i]+=1.f/(prior*prior);
    if(!factor(h)||!solve(h,rhs))return false;
    for(unsigned i=0;i<6;++i)w[i]=rhs[i];
    return true;
}
}
inline RobustRotationMapResult estimateRobustRotationMap(const RotationMapInput& in) {
    using namespace rotation_map_detail;
    using namespace robust_rotation_map_detail;
    RobustRotationMapResult result{};
    auto& out=result.observation;
    out.refStamp=in.refStamp;out.stamp=in.stamp;out.epoch=in.epoch;
    out.status=RotationMapStatus::invalid;
    if(in.count>16||in.stamp<=in.refStamp||in.stamp-in.refStamp>140000||
       !(in.fx>=1&&in.fx<=4096&&in.fy>=1&&in.fy<=4096)||
       !finite(in.cx)||!finite(in.cy))return result;
    // Validate even the points that might subsequently be discarded.
    for(unsigned i=0;i<in.count;++i){
        const auto& p=in.points[i];
        if(!(std::fabs((p.u-in.cx)/in.fx)<=2&&std::fabs((p.v-in.cy)/in.fy)<=2&&
             std::fabs(p.mU-p.u)<=4096&&std::fabs(p.mV-p.v)<=4096))return result;
    }
    if(in.count<10){out.status=RotationMapStatus::spread;return result;}
    float w[6]={};
    out.status=RotationMapStatus::singular;
    for(unsigned iter=0;iter<4;++iter){
        ++result.fitAttempts;
        if(!fit(in,w,iter!=0))return result;
    }
    RotationMapInput selected{};
    selected.refStamp=in.refStamp;selected.stamp=in.stamp;selected.epoch=in.epoch;
    selected.fx=in.fx;selected.fy=in.fy;selected.cx=in.cx;selected.cy=in.cy;
    for(unsigned i=0;i<in.count;++i){
        const auto& p=in.points[i];
        float a[2][6];rows((p.u-in.cx)/in.fx,(p.v-in.cy)/in.fy,in.fx,in.fy,a);
        const float e=residual(p,a,w);
        if(!finite(e))return result;
        if(e<=1.1f){
            selected.points[selected.count++]=p;
            result.selectedMask|=uint16_t(1u<<i);
        }
    }
    out.count=selected.count;
    if(selected.count<10||5u*selected.count<3u*in.count){
        out.status=RotationMapStatus::spread;return result;
    }
    // Reuse all-point baseline for selected subset: same spread, time,
    // Cholesky, prior, heuristic cost gate, conditional covariance.
    ++result.fitAttempts;
    out=estimateRotationMap(selected);
    return result;
}
} // namespace ase
