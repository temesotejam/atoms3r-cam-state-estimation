#pragma once
#include <cmath>
namespace ase {
// B: active whitened rotation rows, in observation-camera tangent coordinates.
// S,z: the matching pre-gate snapshot. Outputs are diagnostic only.
struct InnovationAxes { float z[3]; unsigned mask; };
inline InnovationAxes cloneInnovationAxes(const float (&b)[3][3], const float (&s)[3][3], const float (&z)[3], unsigned rank) {
    InnovationAxes out{};
    if(rank<1 || rank>3) return out;
    float scale=0;
    for(unsigned i=0;i<rank;++i){
        if(!std::isfinite(z[i])) return out;
        for(unsigned j=0;j<3;++j){
            if(!std::isfinite(b[i][j])) return out;
            const float x=std::fabs(b[i][j]); if(x>scale) scale=x;
        }
        for(unsigned j=0;j<rank;++j) if(!std::isfinite(s[i][j]) || s[i][j]!=s[j][i]) return out;
    }
    if(!(scale>0)) return out;
    // B^T/scale=Q R, twice modified Gram-Schmidt. No Gram matrix.
    float q[3][3]={},r[3][3]={};
    for(unsigned i=0;i<rank;++i){
        float v[3]; for(unsigned k=0;k<3;++k) v[k]=b[i][k]/scale;
        for(unsigned pass=0;pass<2;++pass) for(unsigned j=0;j<i;++j){
            float d=0; for(unsigned k=0;k<3;++k) d+=q[j][k]*v[k];
            r[j][i]+=d; for(unsigned k=0;k<3;++k) v[k]-=d*q[j][k];
        }
        float n=0; for(float x:v) n+=x*x;
        if(!(n>1e-10f)) return out; // provisional relative rank threshold
        r[i][i]=std::sqrt(n); for(unsigned k=0;k<3;++k) q[i][k]=v[k]/r[i][i];
    }
    for(unsigned axis=0;axis<3;++axis){
        float w[3]={};
        for(unsigned i=rank;i-- >0;){
            float x=q[i][axis]; for(unsigned j=i+1;j<rank;++j) x-=r[i][j]*w[j];
            w[i]=x/r[i][i];
        }
        float err=0;
        for(unsigned k=0;k<3;++k){
            float x=-(k==axis?1.f:0.f);
            for(unsigned i=0;i<rank;++i) x+=(b[i][k]/scale)*w[i];
            err+=x*x;
        }
        if(!(err<=1e-8f)) continue; // never silently project an unobservable axis
        float n=0,num=0,var=0;
        for(unsigned i=0;i<rank;++i){w[i]/=scale; n+=w[i]*w[i]; num+=w[i]*z[i];}
        if(!(n>0 && n<=.04f)) continue; // provisional white-noise amplification cap
        for(unsigned i=0;i<rank;++i) for(unsigned j=0;j<rank;++j) var+=w[i]*s[i][j]*w[j];
        if(!(var>0) || !std::isfinite(var)) continue;
        const float value=num/std::sqrt(var);
        if(!std::isfinite(value)) continue;
        out.z[axis]=value; out.mask|=1u<<axis;
    }
    return out;
}
} // namespace ase
