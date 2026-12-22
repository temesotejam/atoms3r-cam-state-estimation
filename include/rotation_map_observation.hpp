#pragma once
#include <cmath>
#include <cstdint>
namespace ase {
// Diagnostic only. Predicted undistorted pixel (u,v) and measured patch
// center (mU,mV); use unrounded RotationPrediction::project, not patch().
// delta is left camera-ray rotation residual in radians, eta=t/Z dimensionless.
// Posterior already includes IMU prior; NEVER fuse as independent measurement.
struct RotationMapPoint { float u,v,mU,mV; };
struct RotationMapInput {
    uint64_t refStamp,stamp,epoch;
    float fx,fy,cx,cy;
    unsigned count;
    RotationMapPoint points[16];
};
enum class RotationMapStatus { invalid, spread, singular, gate, candidate };
struct RotationMapObservation {
    uint64_t refStamp,stamp,epoch;
    float delta[3],cov[3][3],cost;
    unsigned count;
    RotationMapStatus status;
    bool fresh(uint64_t now,uint64_t currentEpoch,uint64_t maxAge) const {
        return status==RotationMapStatus::candidate && epoch==currentEpoch &&
            now>=stamp && now-stamp<=maxAge;
    }
};
namespace rotation_map_detail {
inline bool finite(float x) { return std::isfinite(x); }
inline void rows(float x,float y,float fx,float fy,float (&a)[2][6]) {
    const float r[2][6]={{-fx*x*y,fx*(1+x*x),-fx*y,fx,0,-fx*x},
        {-fy*(1+y*y),fy*x*y,fy*x,0,fy,-fy*y}};
    for(unsigned k=0;k<2;++k) for(unsigned j=0;j<6;++j) a[k][j]=r[k][j];
}
// Lower triangular Cholesky in place. Pivot guard is not a condition estimate.
inline bool factor(float (&h)[6][6]) {
    for(unsigned i=0;i<6;++i) {
        const float scale=h[i][i];
        for(unsigned j=0;j<=i;++j) {
            float s=h[i][j];
            for(unsigned k=0;k<j;++k) s-=h[i][k]*h[j][k];
            if(i==j) {
                if(!finite(s)||!(s>scale*1e-6f)||!(s>0)) return false;
                h[i][j]=std::sqrt(s);
            } else h[i][j]=s/h[j][j];
        }
    }
    return true;
}
inline bool solve(const float (&h)[6][6],float (&x)[6]) {
    for(unsigned i=0;i<6;++i) {
        for(unsigned j=0;j<i;++j) x[i]-=h[i][j]*x[j];
        x[i]/=h[i][i];
    }
    for(int i=5;i>=0;--i) {
        for(int j=i+1;j<6;++j) x[i]-=h[j][i]*x[j];
        x[i]/=h[i][i];
        if(!finite(x[i])) return false;
    }
    return true;
}
}
inline RotationMapObservation estimateRotationMap(const RotationMapInput& in) {
    using namespace rotation_map_detail;
    RotationMapObservation out{};
    out.refStamp=in.refStamp;out.stamp=in.stamp;out.epoch=in.epoch;
    out.status=RotationMapStatus::invalid;
    if(in.count>16||in.stamp<=in.refStamp||in.stamp-in.refStamp>140000||
       !(in.fx>=1&&in.fx<=4096&&in.fy>=1&&in.fy<=4096)||
       !finite(in.cx)||!finite(in.cy)) return out;
    out.count=in.count;
    if(in.count<10){out.status=RotationMapStatus::spread;return out;}
    const float prior=.12f*3.14159265358979323846f/180.f,ip=1/(prior*prior);
    const float gate[7]={33.409f,36.191f,38.932f,41.638f,44.314f,46.963f,49.588f};
    float h[6][6]={},w[6]={};
    float minX=1e10f,maxX=-1e10f,minY=1e10f,maxY=-1e10f;
    unsigned quadrants=0;
    for(unsigned i=0;i<in.count;++i) {
        const auto& p=in.points[i];
        const float x=(p.u-in.cx)/in.fx,y=(p.v-in.cy)/in.fy;
        const float b[2]={p.mU-p.u,p.mV-p.v};
        if(!(std::fabs(x)<=2&&std::fabs(y)<=2&&std::fabs(b[0])<=4096&&std::fabs(b[1])<=4096))return out;
        const float px=x*in.fx,py=y*in.fy;
        if(px<minX)minX=px;
        if(px>maxX)maxX=px;
        if(py<minY)minY=py;
        if(py>maxY)maxY=py;
        quadrants|=1u<<(unsigned(x>=0)+2u*unsigned(y>=0));
        float a[2][6];rows(x,y,in.fx,in.fy,a);
        for(unsigned k=0;k<2;++k) for(unsigned j=0;j<6;++j) {
            const float v=12*a[k][j];
            w[j]+=v*b[k];
            for(unsigned l=0;l<=j;++l) h[j][l]+=v*a[k][l];
        }
    }
    unsigned nq=0;for(unsigned i=0;i<4;++i)nq+=(quadrants>>i)&1u;
    if(maxX-minX<60||maxY-minY<40||nq<3){out.status=RotationMapStatus::spread;return out;}
    for(unsigned i=0;i<3;++i)h[i][i]+=ip;
    out.status=RotationMapStatus::singular;
    if(!factor(h)||!solve(h,w))return out;
    float cost=ip*(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);
    for(unsigned i=0;i<in.count;++i) {
        const auto& p=in.points[i];float a[2][6];
        rows((p.u-in.cx)/in.fx,(p.v-in.cy)/in.fy,in.fx,in.fy,a);
        float b[2]={p.mU-p.u,p.mV-p.v};
        for(unsigned k=0;k<2;++k){for(unsigned j=0;j<6;++j)b[k]-=a[k][j]*w[j];cost+=12*b[k]*b[k];}
    }
    if(!finite(cost))return out;
    out.cost=cost;
    if(cost>gate[in.count-10]){out.status=RotationMapStatus::gate;return out;}
    // Same factor, three RHS: top-left block of inverse is marginalized posterior.
    float cov[3][3]={};
    for(unsigned j=0;j<3;++j){float rhs[6]={};rhs[j]=1;if(!solve(h,rhs))return out;
        for(unsigned i=0;i<3;++i)cov[i][j]=rhs[i];}
    for(unsigned i=0;i<3;++i){if(!(cov[i][i]>0))return out;}
    for(unsigned i=0;i<3;++i){out.delta[i]=w[i];for(unsigned j=0;j<3;++j)out.cov[i][j]=.5f*(cov[i][j]+cov[j][i]);}
    out.status=RotationMapStatus::candidate;return out;
}
} // namespace ase
