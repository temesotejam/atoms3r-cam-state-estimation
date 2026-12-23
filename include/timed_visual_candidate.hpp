#pragma once
#include "rotation_map_observation.hpp"
#include "visual_information_qr.hpp"
namespace ase {
// All-point diagnostic only. Search and linearization still depend on IMU.
// No MAP prior rows, no selected mask, no calibrated covariance or fusion.
enum class VisualCandidateStatus { invalid, spread, translationDegenerate, noRotation, candidate };
struct TimedVisualCandidate {
    uint64_t refStamp,stamp,epoch;
    unsigned count;
    VisualCandidateStatus status;
    VisualQrResult qr;
    bool fresh(uint64_t now,uint64_t currentEpoch,uint64_t maxAge) const {
        return status==VisualCandidateStatus::candidate && epoch==currentEpoch &&
               now>=stamp && now-stamp<=maxAge;
    }
};
inline TimedVisualCandidate visualCandidate(const RotationMapInput& in,VisualQrScratch& work) {
    TimedVisualCandidate out{};
    out.refStamp=in.refStamp;out.stamp=in.stamp;out.epoch=in.epoch;
    if(in.count>16||in.stamp<=in.refStamp||in.stamp-in.refStamp>140000||
       !(in.fx>=1&&in.fx<=4096&&in.fy>=1&&in.fy<=4096)||
       !std::isfinite(in.cx)||!std::isfinite(in.cy))return out;
    out.count=in.count;
    float minX=1e10f,maxX=-1e10f,minY=1e10f,maxY=-1e10f;
    unsigned quadrants=0;
    const float whiten=std::sqrt(12.f); // provisional pixel variance 1/12
    for(unsigned i=0;i<in.count;++i){
        const auto& p=in.points[i];
        const float x=(p.u-in.cx)/in.fx,y=(p.v-in.cy)/in.fy;
        const float b[2]={p.mU-p.u,p.mV-p.v};
        if(!(std::fabs(x)<=2&&std::fabs(y)<=2&&
             std::fabs(b[0])<=4096&&std::fabs(b[1])<=4096))return out;
        const float px=x*in.fx,py=y*in.fy;
        if(px<minX)minX=px;
        if(px>maxX)maxX=px;
        if(py<minY)minY=py;
        if(py>maxY)maxY=py;
        quadrants|=1u<<(unsigned(x>=0)+2u*unsigned(y>=0));
        float a[2][6];rotation_map_detail::rows(x,y,in.fx,in.fy,a);
        for(unsigned k=0;k<2;++k){
            for(unsigned j=0;j<3;++j){
                work.a[2*i+k][j]=whiten*a[k][j+3];
                work.a[2*i+k][j+3]=whiten*a[k][j];
            }
            work.a[2*i+k][6]=whiten*b[k];
        }
    }
    unsigned nq=0;for(unsigned i=0;i<4;++i)nq+=(quadrants>>i)&1u;
    if(in.count<10||maxX-minX<60||maxY-minY<40||nq<3){
        out.status=VisualCandidateStatus::spread;return out;
    }
    out.qr=compressVisualRows(work,2*in.count);
    switch(out.qr.status){
        case VisualQrStatus::invalid: break;
        case VisualQrStatus::translationDegenerate:out.status=VisualCandidateStatus::translationDegenerate;break;
        case VisualQrStatus::noRotation:out.status=VisualCandidateStatus::noRotation;break;
        case VisualQrStatus::candidate:out.status=VisualCandidateStatus::candidate;break;
    }
    return out;
}
} // namespace ase
