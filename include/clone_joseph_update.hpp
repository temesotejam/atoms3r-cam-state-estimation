#pragma once
#include <cmath>
namespace ase {
// Error order: current attitude, gyro bias, reference attitude, observed attitude.
// P must be symmetric PSD (possibly singular). H is whitened, R=I, first 6 columns zero.
// No timestamp checking or nominal-state injection here; caller commits both together.
struct CloneCovariance { float p[12][12]; };
struct CloneCorrection { CloneCovariance covariance; float dx[12]; float nis; };
struct CloneUpdateScratch { float a[12][12], b[12][12], c[12][12], u[12][3], k[12][3]; };
// Optional pre-gate diagnostic; rank==0 means unavailable. Never use a
// previous snapshot after a failed call. This is not a posterior covariance.
struct CloneInnovationSnapshot { float s[3][3], z[3], nis; unsigned rank; };
enum class CloneUpdateStatus { invalid, innovation, correctionLimit, accepted };
namespace clone_detail {
inline bool finite(float x){return std::isfinite(x);}
inline void rightJacobian(const float* v,float (&j)[3][3]){
    const float t2=v[0]*v[0]+v[1]*v[1]+v[2]*v[2];
    float a,b;
    if(t2<.01f){a=.5f-t2/24+t2*t2/720;b=1.f/6-t2/120+t2*t2/5040;}
    else {const float t=std::sqrt(t2);a=(1-std::cos(t))/t2;b=(t-std::sin(t))/(t2*t);}
    const float w[3][3]={{0,-v[2],v[1]},{v[2],0,-v[0]},{-v[1],v[0],0}};
    for(unsigned i=0;i<3;++i)for(unsigned k=0;k<3;++k)
        j[i][k]=(i==k?1.f:0.f)-a*w[i][k]+b*(v[i]*v[k]-(i==k?t2:0.f));
}
inline void solve(const float (&l)[3][3],float* x,unsigned r){
    for(unsigned i=0;i<r;++i){for(unsigned j=0;j<i;++j)x[i]-=l[i][j]*x[j];x[i]/=l[i][i];}
    for(unsigned i=r;i-- >0;){for(unsigned j=i+1;j<r;++j)x[i]-=l[j][i]*x[j];x[i]/=l[i][i];}
}
} // namespace clone_detail
inline CloneUpdateStatus cloneJosephUpdateWithDiagnostic(const CloneCovariance& prior,const float (&h)[3][6],const float (&z)[3],unsigned r,float gate,float maxAngle,CloneUpdateScratch& w,CloneCorrection& out,CloneInnovationSnapshot* diag){
    if(diag)*diag=CloneInnovationSnapshot{};
    using namespace clone_detail;
    using Status=CloneUpdateStatus;
    if(r<1||r>3||!finite(gate)||gate<0||!(maxAngle>0&&maxAngle<=.5f))return Status::invalid;
    const auto& p=prior.p;
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)
        if(!finite(p[i][j])||p[i][j]!=p[j][i]||(i==j&&p[i][i]<0))return Status::invalid;
    for(unsigned a=0;a<r;++a){if(!finite(z[a]))return Status::invalid;for(float x:h[a])if(!finite(x))return Status::invalid;}
    for(unsigned i=0;i<12;++i)for(unsigned a=0;a<r;++a){float s=0;for(unsigned j=0;j<6;++j)s+=p[i][j+6]*h[a][j];w.u[i][a]=s;}
    float l[3][3]={};
    for(unsigned i=0;i<r;++i)for(unsigned j=0;j<=i;++j){
        float s=(i==j?1.f:0.f);for(unsigned k=0;k<6;++k)s+=.5f*(h[i][k]*w.u[k+6][j]+h[j][k]*w.u[k+6][i]);
        if(diag)diag->s[i][j]=diag->s[j][i]=s;
        for(unsigned k=0;k<j;++k)s-=l[i][k]*l[j][k];
        if(!finite(s))return Status::invalid;
        if(i==j){if(!(s>0))return Status::invalid;l[i][j]=std::sqrt(s);}else l[i][j]=s/l[j][j];
    }
    float q[3]={};for(unsigned i=0;i<r;++i)q[i]=z[i];solve(l,q,r);
    float nis=0;for(unsigned i=0;i<r;++i)nis+=z[i]*q[i];
    if(!finite(nis)||nis<0)return Status::invalid;
    if(diag){
        for(unsigned i=0;i<r;++i)diag->z[i]=z[i];
        diag->nis=nis;diag->rank=r;
    }
    if(nis>gate)return Status::innovation;
    float dx[12]={};
    for(unsigned i=0;i<12;++i){for(unsigned j=0;j<r;++j)w.k[i][j]=w.u[i][j];solve(l,w.k[i],r);for(unsigned j=0;j<r;++j)dx[i]+=w.k[i][j]*z[j];if(!finite(dx[i]))return Status::invalid;}
    for(unsigned o=0;o<12;o+=3)if(o!=3){float s=0;for(unsigned j=0;j<3;++j)s+=dx[o+j]*dx[o+j];if(!(s<=maxAngle*maxAngle))return Status::correctionLimit;}
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j){float s=(i==j?1.f:0.f);if(j>=6)for(unsigned k=0;k<r;++k)s-=w.k[i][k]*h[k][j-6];w.a[i][j]=s;}
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j){float s=0;for(unsigned k=0;k<12;++k)s+=w.a[i][k]*p[k][j];w.b[i][j]=s;}
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<=i;++j){float s=0,t=0;for(unsigned k=0;k<12;++k){s+=w.b[i][k]*w.a[j][k];t+=w.b[j][k]*w.a[i][k];}s=.5f*s+.5f*t;for(unsigned k=0;k<r;++k)s+=w.k[i][k]*w.k[j][k];w.c[i][j]=w.c[j][i]=s;}
    // Reset left and right with 3x3 blocks; bias block is identity.
    float g[4][3][3]={};
    for(unsigned o=0;o<4;++o){if(o==1){for(unsigned k=0;k<3;++k)g[o][k][k]=1;}else rightJacobian(dx+3*o,g[o]);}
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j){float s=0;for(unsigned k=0;k<3;++k)s+=g[i/3][i%3][k]*w.c[3*(i/3)+k][j];w.b[i][j]=s;}
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<=i;++j){float s=0,t=0;for(unsigned k=0;k<3;++k){s+=w.b[i][3*(j/3)+k]*g[j/3][j%3][k];t+=w.b[j][3*(i/3)+k]*g[i/3][i%3][k];}s=.5f*s+.5f*t;if(!finite(s)||(i==j&&s<0))return Status::invalid;w.a[i][j]=w.a[j][i]=s;}
    // No change to out on rejection; scratch is always disposable. PSD is not guaranteed by diagonal checks.
    for(unsigned i=0;i<12;++i){out.dx[i]=dx[i];for(unsigned j=0;j<12;++j)out.covariance.p[i][j]=w.a[i][j];}out.nis=nis;
    return Status::accepted;
}
// Keep the original API, including its function type, for baseline users.
inline CloneUpdateStatus cloneJosephUpdate(const CloneCovariance& prior,const float (&h)[3][6],const float (&z)[3],unsigned r,float gate,float maxAngle,CloneUpdateScratch& w,CloneCorrection& out){
    return cloneJosephUpdateWithDiagnostic(prior,h,z,r,gate,maxAngle,w,out,nullptr);
}
} // namespace ase
