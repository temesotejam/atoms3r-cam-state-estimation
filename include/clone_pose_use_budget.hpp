#pragma once
#include "clone_pose_extrapolation.hpp"
namespace ase {
// Numeric gate only. Caller must authenticate the prediction, original budget,
// source sample/rate and owner/retained ticket under external serialization.
// In particular, do not substitute a fresh budget for the issued budget.
inline bool validPoseUseBudget(PoseExtrapolationBudget b){
    return b.maxAgeUs&&b.maxAgeUs<=20000&&std::isfinite(b.rateError)&&b.rateError>=0&&
        std::isfinite(b.acceleration)&&b.acceleration>=0&&std::isfinite(b.allowed)&&b.allowed>=0&&
        std::isfinite(b.numericReserve)&&b.numericReserve>=0;
}
// Recompute the whole bound with the stricter of issued and current policies.
// Age is sample-to-use, not target-to-use. No sqrt/trig or quaternion recompute.
// This is a float estimate with a configured reserve, not directed rounding.
inline bool poseUseBound(const PoseExtrapolation& p,Vec3 rate,uint64_t sourceUs,
    uint64_t useUs,PoseExtrapolationBudget issued,PoseExtrapolationBudget current,float& out){
    if(!validPoseUseBudget(issued)||!validPoseUseBudget(current)||!finite(rate)||
       !sourceUs||p.sampleUs!=sourceUs||p.targetUs<sourceUs||useUs<p.targetUs||
       useUs-sourceUs>issued.maxAgeUs||useUs-sourceUs>current.maxAgeUs||
       !std::isfinite(p.addedBound)||p.addedBound<0||p.addedBound>issued.allowed)return false;
    const float n=p.q.w*p.q.w+p.q.x*p.q.x+p.q.y*p.q.y+p.q.z*p.q.z;
    if(!(n>=.99f&&n<=1.01f))return false;
    const float h=float(p.targetUs-sourceUs)*1e-6f;
    const float d=float(useUs-p.targetUs)*1e-6f;
    const float a=std::fabs(rate.x*h)+std::fabs(rate.y*h)+std::fabs(rate.z*h);
    if(!(a<=.5f))return false;
    const float w=std::fabs(rate.x)+std::fabs(rate.y)+std::fabs(rate.z);
    const float e=std::fmax(issued.rateError,current.rateError);
    const float A=std::fmax(issued.acceleration,current.acceleration);
    const float reserve=std::fmax(issued.numericReserve,current.numericReserve);
    const float base=reserve+h*(e+.5f*A*h)+a*a*a/12.f;
    const float bound=std::fmax(base,p.addedBound)+d*(w+e+A*(h+.5f*d));
    if(!std::isfinite(base)||!std::isfinite(bound)||bound>issued.allowed||bound>current.allowed)return false;
    out=bound;return true;
}
} // namespace ase
