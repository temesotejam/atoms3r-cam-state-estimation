#pragma once
#include "tilt.hpp"
namespace ase {
// Independent read-only candidate. Owner must validate full axes, current
// epoch/revision/generation and thermal provenance before AND at use. Same-time
// rate must already have temperature and residual bias removed. No recovery.
struct PoseExtrapolationBudget {
    float rateError, acceleration, allowed, numericReserve; // rad/s, rad/s^2, rad, rad
    uint64_t maxAgeUs;
};
struct PoseExtrapolation {
    Quat q;
    uint64_t sampleUs, targetUs;
    float addedBound;
};
inline bool extrapolatePose(Quat q, Vec3 rate, uint64_t sampleUs, uint64_t rateUs,
    uint64_t now, uint8_t validatedAxes, PoseExtrapolationBudget b, PoseExtrapolation& out) {
    if(validatedAxes!=3||!sampleUs||rateUs!=sampleUs||now<sampleUs||
       !b.maxAgeUs||b.maxAgeUs>20000||now-sampleUs>b.maxAgeUs||!finite(rate)) return false;
    if(!std::isfinite(b.rateError)||!std::isfinite(b.acceleration)||
       !std::isfinite(b.allowed)||!std::isfinite(b.numericReserve)||
       b.rateError<0||b.acceleration<0||b.allowed<0||b.numericReserve<0) return false;
    const float n=q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z;
    if(!(n>=.99f&&n<=1.01f)) return false;
    const float h=float(now-sampleUs)*1e-6f;
    const float x=rate.x*h,y=rate.y*h,z=rate.z*h;
    // L1 >= L2: avoid a second sqrt in the cubic approximation bound.
    const float a=std::fabs(x)+std::fabs(y)+std::fabs(z);
    if(!(a<=.5f)) return false; // candidate small-angle domain
    const float bound=b.numericReserve+h*(b.rateError+.5f*b.acceleration*h)+a*a*a/12.f;
    if(!std::isfinite(bound)||bound>b.allowed) return false;
    Quat p={q.w-.5f*(q.x*x+q.y*y+q.z*z),
        q.x+.5f*(q.w*x+q.y*z-q.z*y),
        q.y+.5f*(q.w*y+q.z*x-q.x*z),
        q.z+.5f*(q.w*z+q.x*y-q.y*x)};
    if(!normalize(p)) return false;
    out={p,sampleUs,now,bound}; return true;
}
} // namespace ase
