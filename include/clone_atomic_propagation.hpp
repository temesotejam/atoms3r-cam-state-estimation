#pragma once
#include "tilt.hpp"
#include "clone_lifecycle.hpp"
#include "clone_physical_noise.hpp"
namespace ase {
// Single owner, no concurrent readers or callbacks. Caller initializes q and P,
// anchors lifecycle clock, owns n and verifies actual gyro coverage [start,end].
// Bias is the nominal estimate (rad/s), densities continuous squared SI units.
// Scratch is disposable and must not alias state. On false q/P/clock unchanged.
struct CloneAtomicScratch {
    CloneTransition f;
    CloneProcessNoise noise;
    ClonePropagationScratch propagation;
};
inline bool cloneNominalCandidate(Quat q,const float (&omega)[3],float dt,Quat& out){
    if(!(dt>0&&dt<=.02f))return false;
    const float norm=q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z;
    if(!(norm>=.99f&&norm<=1.01f))return false;
    const float x=omega[0]*dt,y=omega[1]*dt,z=omega[2]*dt;
    const float t=x*x+y*y+z*z;
    if(!(t<=1.f))return false;
    const float c=1+t*(-1.f/8+t*(1.f/384+t*(-1.f/46080+t/10321920)));
    const float s=.5f+t*(-1.f/48+t*(1.f/3840+t*(-1.f/645120+t/185794560)));
    const float a=s*x,b=s*y,d=s*z;
    Quat candidate={q.w*c-q.x*a-q.y*b-q.z*d,
        q.w*a+q.x*c+q.y*d-q.z*b,
        q.w*b-q.x*d+q.y*c+q.z*a,
        q.w*d+q.x*b-q.y*a+q.z*c};
    if(!normalize(candidate))return false;
    out=candidate;return true;
}
inline bool propagateCloneAtomic(Quat& q,CloneCovariance& p,unsigned n,
    CloneLifecycle& clock,uint64_t start,uint64_t end,Vec3 gyro,Vec3 bias,
    float sg2,float sb2,CloneAtomicScratch& work){
    if(!start||start!=clock.time()||end<=start||end-start>20000||
        (n!=6&&n!=9&&n!=12)||!finite(gyro)||!finite(bias))return false;
    const float dt=float(end-start)*1e-6f;
    const float omega[3]={gyro.x-bias.x,gyro.y-bias.y,gyro.z-bias.z};
    Quat candidate;
    if(!cloneNominalCandidate(q,omega,dt,candidate)||
       !cloneTransition(omega,dt,work.f)||
       !clonePhysicalNoise(omega,dt,sg2,sb2,work.noise)||
       !propagateCloneBlocks(p,n,work.f,work.noise,work.propagation))return false;
    // All fallible work done. advance cannot reject: end>start==clock.time(),
    // and the single owner has not changed clock. No publish inside this call.
    q=candidate;
    (void)clock.advance(end);
    return true;
}
} // namespace ase
