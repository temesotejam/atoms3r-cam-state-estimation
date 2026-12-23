#pragma once
#include <cmath>
#include <utility>
namespace ase {
// White rows [translation(3), left-camera rotation(rad)(3), residual].
// Caller owns scratch; mutated on every valid attempt. No IMU prior here.
struct VisualQrScratch { float a[32][7]; };
enum class VisualQrStatus { invalid, translationDegenerate, noRotation, candidate };
struct VisualQrResult {
    float row[3][4]; // original rotation axis order; unit observation noise
    unsigned rank, rotations;
    VisualQrStatus status;
    // Diagnostic only; defined after full translation rank, including rank zero.
    // df==0 means no residual degrees of freedom; do not gate on it.
    float tailSsq;
    unsigned tailDof;
};
inline VisualQrResult compressVisualRows(VisualQrScratch& work, unsigned n) {
    VisualQrResult out{};
    if(n<4||n>32) return out;
    auto& a=work.a;
    for(unsigned i=0;i<n;++i) for(unsigned j=0;j<7;++j)
        if(!(std::fabs(a[i][j])<=1e6f)) return out;
    auto norm=[&](unsigned j,unsigned k){float s=0;for(unsigned i=k;i<n;++i)s+=a[i][j]*a[i][j];return std::sqrt(s);};
    float scale[2]={}; unsigned perm[6]={0,1,2,3,4,5};
    for(unsigned j=0;j<6;++j){float v=norm(j,0);if(v>scale[j/3])scale[j/3]=v;}
    for(unsigned k=0;k<6 && k<n;++k){
        unsigned p=k;float best=norm(k,k);
        for(unsigned j=k+1;j<(k<3?3u:6u);++j){float v=norm(j,k);if(v>best){best=v;p=j;}}
        if(!(best>1e-5f*scale[k/3])){
            if(k<3){out.status=VisualQrStatus::translationDegenerate;return out;}break;
        }
        if(p!=k){for(unsigned i=0;i<n;++i)std::swap(a[i][p],a[i][k]);std::swap(perm[p],perm[k]);}
        for(unsigned i=k+1;i<n;++i){
            const float x=a[k][k],y=a[i][k];if(y==0)continue;
            const float h=std::hypot(x,y);if(!(h>0)||!std::isfinite(h))return VisualQrResult{};
            const float c=x/h,s=y/h;
            for(unsigned j=k+1;j<7;++j){const float u=a[k][j],v=a[i][j];a[k][j]=c*u+s*v;a[i][j]=c*v-s*u;}
            a[k][k]=h;a[i][k]=0;++out.rotations;
        }
        if(k>=3)++out.rank;
    }
    for(unsigned i=0;i<out.rank;++i){
        for(unsigned j=i+3;j<6;++j)out.row[i][perm[j]-3]=a[i+3][j];
        out.row[i][3]=a[i+3][6];
    }
    out.tailDof=n-3-out.rank;
    for(unsigned i=3+out.rank;i<n;++i)out.tailSsq+=a[i][6]*a[i][6];
    if(!std::isfinite(out.tailSsq))return VisualQrResult{};
    out.status=out.rank?VisualQrStatus::candidate:VisualQrStatus::noRotation;
    return out;
}
} // namespace ase
