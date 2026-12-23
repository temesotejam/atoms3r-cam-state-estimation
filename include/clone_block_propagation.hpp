#pragma once
#include "clone_joseph_update.hpp"
#include <cmath>
namespace ase {
// Right error: Rtrue=R Exp(e), bias error=true-estimate. SI units.
struct CloneTransition { float g[3][6]; }; // [Exp(-phi), -dt Jr(phi)]
struct CloneProcessNoise { float q[6][6]; }; // discrete, symmetric PSD; caller constructs it
struct ClonePropagationScratch { float w[3][12], tt[6], bb[6]; };
// Constant corrected gyro over dt. Provisional bounded step; split larger steps.
inline bool cloneTransition(const float (&omega)[3],float dt,CloneTransition& out){
    if(!(dt>0&&dt<=.1f))return false;
    float v[3]={omega[0]*dt,omega[1]*dt,omega[2]*dt};
    const float t2=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    if(!(t2<=1.f))return false;
    float a,b,c;
    if(t2<.01f){a=1-t2/6+t2*t2/120;b=.5f-t2/24+t2*t2/720;c=1.f/6-t2/120+t2*t2/5040;}
    else{const float t=std::sqrt(t2);a=std::sin(t)/t;b=(1-std::cos(t))/t2;c=(t-std::sin(t))/(t2*t);}
    const float x[3][3]={{0,-v[2],v[1]},{v[2],0,-v[0]},{-v[1],v[0],0}};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        const float id=i==j?1.f:0.f, xx=v[i]*v[j]-id*t2;
        out.g[i][j]=id-a*x[i][j]+b*xx;
        out.g[i][j+3]=-dt*(id-b*x[i][j]+c*xx);
    }
    return true;
}
// Single owner; p and q must be symmetric PSD (singular clones allowed).
// Reject nonfinite, nonsymmetric, negative diagonal, or nonzero inactive entries.
// These checks do NOT prove PSD. On failure p unchanged; scratch disposable.
inline bool propagateCloneBlocks(CloneCovariance& p,unsigned n,const CloneTransition& f,const CloneProcessNoise& q,ClonePropagationScratch& s){
    if(n!=6&&n!=9&&n!=12)return false;
    for(unsigned i=0;i<12;++i)for(unsigned j=i;j<12;++j){
        const float x=p.p[i][j];
        if(!std::isfinite(x)||x!=p.p[j][i]||(i==j&&x<0)||((i>=n||j>=n)&&x!=0))return false;
    }
    for(unsigned i=0;i<6;++i)for(unsigned j=i;j<6;++j){
        const float x=q.q[i][j];
        if(!std::isfinite(x)||x!=q.q[j][i]||(i==j&&x<0))return false;
    }
    for(const auto& r:f.g)for(float x:r)if(!std::isfinite(x))return false;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<n;++j){
        float x=0;for(unsigned k=0;k<6;++k)x+=f.g[i][k]*p.p[k][j];
        if(!std::isfinite(x))return false;
        s.w[i][j]=x;
    }
    unsigned k=0;
    for(unsigned i=0;i<3;++i)for(unsigned j=i;j<3;++j){
        float x=0;for(unsigned l=0;l<6;++l)x+=s.w[i][l]*f.g[j][l];
        x+=q.q[i][j];if(!std::isfinite(x)||(i==j&&x<0))return false;
        s.tt[k++]=x;
    }
    for(unsigned i=0;i<3;++i)for(unsigned j=3;j<6;++j){
        s.w[i][j]+=q.q[i][j];if(!std::isfinite(s.w[i][j]))return false;
    }
    k=0;
    for(unsigned i=3;i<6;++i)for(unsigned j=i;j<6;++j){
        const float x=p.p[i][j]+q.q[i][j];if(!std::isfinite(x)||(i==j&&x<0))return false;
        s.bb[k++]=x;
    }
    // Commit only after all checks. Frozen clone and bias-clone blocks unchanged.
    k=0;for(unsigned i=0;i<3;++i)for(unsigned j=i;j<3;++j)p.p[i][j]=p.p[j][i]=s.tt[k++];
    for(unsigned i=0;i<3;++i)for(unsigned j=3;j<n;++j)p.p[i][j]=p.p[j][i]=s.w[i][j];
    k=0;for(unsigned i=3;i<6;++i)for(unsigned j=i;j<6;++j)p.p[i][j]=p.p[j][i]=s.bb[k++];
    return true;
}
} // namespace ase
