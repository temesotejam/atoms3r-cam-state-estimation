#include "clone_block_propagation.hpp"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <algorithm>
using namespace ase;
static uint32_t seed=71001;
static double rnd(){seed=1664525u*seed+1013904223u;return 2.0*seed/4294967296.0-1;}
int main(){
    double maxLocal=0,maxAccum=0,maxF=0;unsigned steps=0;
    ClonePropagationScratch w{};
    for(unsigned n:{6u,9u,12u})for(unsigned trial=0;trial<100;++trial){
        CloneCovariance p{};double ref[12][12]={},l[6][6];
        for(auto& row:l)for(double& x:row)x=.05*rnd();
        for(unsigned i=0;i<n;++i)for(unsigned j=i;j<n;++j){
            double v=0;for(unsigned k=0;k<6;++k)v+=l[i<6?i:(i-6)%3][k]*l[j<6?j:(j-6)%3][k];
            p.p[i][j]=p.p[j][i]=float(v);ref[i][j]=ref[j][i]=p.p[i][j];
        }
        for(unsigned step=0;step<30;++step){
            float omega[3]={float(10*rnd()),float(10*rnd()),float(10*rnd())};
            const float dt=float(.001+.009*(rnd()+1)/2);CloneTransition f{};assert(cloneTransition(omega,dt,f));
            // Independent double power series of Exp(-[phi]x) and its integral.
            double v[3]={double(omega[0])*dt,double(omega[1])*dt,double(omega[2])*dt};
            double x[3][3]={{0,v[2],-v[1]},{-v[2],0,v[0]},{v[1],-v[0],0}};
            double pow[3][3]={},a[3][3]={},b[3][3]={};
            for(unsigned i=0;i<3;++i)pow[i][i]=1;
            for(unsigned m=0;m<14;++m){
                double next[3][3]={};
                for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
                    a[i][j]+=pow[i][j];b[i][j]-=dt*pow[i][j]/(m+1);
                    for(unsigned k=0;k<3;++k)next[i][j]+=pow[i][k]*x[k][j]/(m+1);
                }
                std::memcpy(pow,next,sizeof pow);
            }
            for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
                maxF=std::max(maxF,std::fabs(f.g[i][j]-a[i][j]));maxF=std::max(maxF,std::fabs(f.g[i][j+3]-b[i][j]));
            }
            CloneProcessNoise q{};for(auto& row:l)for(double& z:row)z=.0003*rnd();
            for(unsigned i=0;i<6;++i)for(unsigned j=i;j<6;++j){double z=0;for(unsigned k=0;k<6;++k)z+=l[i][k]*l[j][k];q.q[i][j]=q.q[j][i]=float(z);}
            const CloneCovariance old=p;assert(propagateCloneBlocks(p,n,f,q,w));
            double F[12][12]={};for(unsigned i=0;i<3;++i)for(unsigned j=0;j<6;++j)F[i][j]=f.g[i][j];for(unsigned i=3;i<n;++i)F[i][i]=1;
            for(unsigned mode=0;mode<2;++mode){
                double next[12][12]={},tmp[12][12]={};
                for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n;++j)for(unsigned k=0;k<n;++k)tmp[i][j]+=F[i][k]*(mode?ref[k][j]:old.p[k][j]);
                double err=0,scale=0;
                for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n;++j){
                    for(unsigned k=0;k<n;++k)next[i][j]+=tmp[i][k]*F[j][k];
                    if(i<6&&j<6)next[i][j]+=q.q[i][j];
                    const double d=p.p[i][j]-next[i][j];err+=d*d;scale+=next[i][j]*next[i][j];
                }
                const double rel=std::sqrt(err/scale);assert(rel<5e-6);
                if(mode){maxAccum=std::max(maxAccum,rel);std::memcpy(ref,next,sizeof ref);}else maxLocal=std::max(maxLocal,rel);
            }
            for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j){
                assert(std::isfinite(p.p[i][j])&&p.p[i][j]==p.p[j][i]);
                if((i>=3&&j>=6)||(j>=3&&i>=6))assert(p.p[i][j]==old.p[i][j]);
                if(i>=n||j>=n)assert(p.p[i][j]==0);
            }
            ++steps;
        }
    }
    assert(maxF<2e-6);
    CloneCovariance p{};CloneProcessNoise q{};CloneTransition f{};float z[3]={};
    assert(cloneTransition(z,.005f,f));assert(f.g[0][0]==1&&f.g[0][3]==-.005f);
    assert(!cloneTransition(z,0,f));assert(!cloneTransition(z,.2f,f));
    p.p[0][0]=1;const auto old=p;
    assert(!propagateCloneBlocks(p,7,f,q,w));assert(!std::memcmp(&p,&old,sizeof p));
    q.q[0][1]=1;assert(!propagateCloneBlocks(p,6,f,q,w));assert(!std::memcmp(&p,&old,sizeof p));q={};
    f.g[0][0]=std::numeric_limits<float>::max();assert(!propagateCloneBlocks(p,6,f,q,w));assert(!std::memcmp(&p,&old,sizeof p));
    f.g[0][0]=std::numeric_limits<float>::quiet_NaN();assert(!propagateCloneBlocks(p,6,f,q,w));assert(!std::memcmp(&p,&old,sizeof p));
    std::printf("steps=%u maxLocal=%.9g maxAccum=%.9g maxF=%.9g sizes=%zu/%zu/%zu/%zu\n",steps,maxLocal,maxAccum,maxF,sizeof p,sizeof w,sizeof f,sizeof q);
}
