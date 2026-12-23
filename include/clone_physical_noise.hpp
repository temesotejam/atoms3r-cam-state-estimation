#pragma once
#include "clone_block_propagation.hpp"
#include <limits>
namespace ase {
// Continuous-time squared noise densities in SI, NOT discrete sample variances.
// Isotropic independent gyro white noise and bias random walk; constant omega.
// Same bounded step as cloneTransition. Reject unsafe scaling before writing out.
inline bool clonePhysicalNoise(const float (&omega)[3],float dt,float sg2,float sb2,CloneProcessNoise& out){
    if(!(dt>0&&dt<=.1f)||!std::isfinite(sg2)||!std::isfinite(sb2)||sg2<0||sb2<0)return false;
    const float v[3]={omega[0]*dt,omega[1]*dt,omega[2]*dt};
    const float t=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    if(!(t<=1.f))return false;
    const float white=sg2*dt, s1=sb2*dt, s2=s1*dt, s3=s2*dt;
    // Conservative guard against lost positive diagonal scales on FTZ hardware.
    const float floor=16*std::numeric_limits<float>::min();
    if((sg2>0&&white<floor)||(sb2>0&&s3<floor)||!std::isfinite(white+s3))return false;
    const float a=1.f/6+t*(-1.f/120+t*(1.f/5040+t*(-1.f/362880+t/39916800)));
    const float b=1.f/24+t*(-1.f/720+t*(1.f/40320+t*(-1.f/3628800+t/479001600)));
    const float c=1.f/60+t*(-1.f/2520+t*(1.f/181440+t*(-1.f/19958400+t/3113510400.f)));
    const float x[3][3]={{0,-v[2],v[1]},{v[2],0,-v[0]},{-v[1],v[0],0}};
    for(unsigned i=0;i<3;++i)for(unsigned j=i;j<3;++j){
        const float id=i==j?1.f:0.f, xx=v[i]*v[j]-id*t;
        out.q[i][j]=out.q[j][i]=s3*(id/3+c*xx)+id*white;
        out.q[i+3][j+3]=out.q[j+3][i+3]=id*s1;
    }
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        const float id=i==j?1.f:0.f, xx=v[i]*v[j]-id*t;
        out.q[i][j+3]=out.q[j+3][i]=s2*(-.5f*id+a*x[i][j]-b*xx);
    }
    return true;
}
} // namespace ase
