#pragma once
#include <cmath>
namespace ase {
// Experimental helper: H columns [reference, observation], N rows in same order.
// N must be the transported gauge, not recomputed from corrected nominal poses.
// Rank is the number of active measurement rows. Failure leaves H unchanged.
// Does not modify residuals or measurement noise; not wired into the estimator.
inline bool projectCloneGauge(float (&h)[3][6], unsigned rank,
                              const float (&n)[6][3]) {
    if(rank<1 || rank>3) return false;
    float scale=0;
    for(const auto& row:n) for(float x:row) {
        if(!std::isfinite(x)) return false;
        if(std::fabs(x)>scale) scale=std::fabs(x);
    }
    if(!(scale>0)) return false;
    for(unsigned i=0;i<rank;++i) for(float x:h[i])
        if(!std::isfinite(x)||std::fabs(x)>1e9f) return false;
    float q[3][6], candidate[3][6];
    float peak=0;
    for(unsigned j=0;j<3;++j) {
        for(unsigned k=0;k<6;++k) q[j][k]=n[k][j]/scale;
        for(unsigned pass=0;pass<2;++pass) for(unsigned i=0;i<j;++i) {
            float d=0;
            for(unsigned k=0;k<6;++k) d+=q[i][k]*q[j][k];
            for(unsigned k=0;k<6;++k) q[j][k]-=d*q[i][k];
        }
        float s=0;
        for(float x:q[j]) s+=x*x;
        const float norm=std::sqrt(s);
        if(norm>peak) peak=norm;
        if(!(norm>1e-4f*peak && norm>0)) return false;
        for(float& x:q[j]) x/=norm;
    }
    // Cheap orthogonality diagnostic; rank threshold is not a condition bound.
    for(unsigned i=0;i<3;++i) for(unsigned j=0;j<=i;++j) {
        float d=0;
        for(unsigned k=0;k<6;++k) d+=q[i][k]*q[j][k];
        if(!(std::fabs(d-(i==j?1.f:0.f))<=2e-5f)) return false;
    }
    for(unsigned i=0;i<rank;++i) {
        for(unsigned k=0;k<6;++k) candidate[i][k]=h[i][k];
        for(unsigned j=0;j<3;++j) {
            float d=0;
            for(unsigned k=0;k<6;++k) d+=candidate[i][k]*q[j][k];
            for(unsigned k=0;k<6;++k) candidate[i][k]-=d*q[j][k];
        }
        for(float x:candidate[i]) if(!std::isfinite(x)) return false;
    }
    for(unsigned i=0;i<rank;++i) for(unsigned k=0;k<6;++k) h[i][k]=candidate[i][k];
    return true;
}
} // namespace ase
