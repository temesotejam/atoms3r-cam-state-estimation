#include "clone_physical_noise.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <algorithm>
using namespace ase;
// Independent double Simpson integration of B(u) via matrix exponential series.
static void reference(const float (&w)[3],float dt,float sg,float sb,double (&q)[6][6]){
    const double v[3]={double(w[0])*dt,double(w[1])*dt,double(w[2])*dt};
    const double a[3][3]={{0,v[2],-v[1]},{-v[2],0,v[0]},{v[1],-v[0],0}};
    for(unsigned k=0;k<=128;++k){
        const double u=k/128., weight=(k==0||k==128?1:k%2?4:2)/384.;
        double m[3][3]={}, term[3][3]={};
        for(int i=0;i<3;++i)m[i][i]=term[i][i]=-u*dt;
        for(int n=1;n<14;++n){
            double next[3][3]={};
            for(int i=0;i<3;++i)for(int j=0;j<3;++j)for(int l=0;l<3;++l)next[i][j]+=term[i][l]*a[l][j]*u/(n+1);
            for(int i=0;i<3;++i)for(int j=0;j<3;++j){term[i][j]=next[i][j];m[i][j]+=next[i][j];}
        }
        for(int i=0;i<3;++i)for(int j=0;j<3;++j){
            for(int l=0;l<3;++l)q[i][j]+=weight*sb*dt*m[i][l]*m[j][l];
            q[i][j+3]+=weight*sb*dt*m[i][j];
        }
    }
    for(int i=0;i<3;++i){q[i][i]+=double(sg)*dt;q[i+3][i+3]=double(sb)*dt;for(int j=0;j<3;++j)q[j+3][i]=q[i][j+3];}
}
int main(){
    std::mt19937 rng(73001);std::uniform_real_distribution<float> d(-1,1),logd(-12,-4);
    double worst=0,pivot=1e9,drift=0;unsigned count=0;
    for(float dt:{.001f,.005f,.01f,.1f})for(float angle:{0.f,.001f,.1f,.5f,.999f})for(int k=0;k<40;++k){
        float w[3]={d(rng),d(rng),d(rng)};float n=std::sqrt(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);for(float& x:w)x*=angle/(dt*n);
        float sg=k%3==0?0:std::pow(10.f,logd(rng)),sb=k%3==1?0:std::pow(10.f,logd(rng));
        CloneProcessNoise q{};assert(clonePhysicalNoise(w,dt,sg,sb,q));double r[6][6]={};reference(w,dt,sg,sb,r);
        for(int bi=0;bi<2;++bi)for(int bj=0;bj<2;++bj){double e=0,s=0;for(int i=bi*3;i<bi*3+3;++i)for(int j=bj*3;j<bj*3+3;++j){assert(q.q[i][j]==q.q[j][i]);e+=std::pow(q.q[i][j]-r[i][j],2);s+=r[i][j]*r[i][j];}if(s>0)worst=std::max(worst,std::sqrt(e/s));else assert(e==0);}
        if(sb>0){double l[6][6]={};for(int i=0;i<6;++i)for(int j=0;j<=i;++j){double x=q.q[i][j]/std::sqrt(double(q.q[i][i])*q.q[j][j]);for(int k2=0;k2<j;++k2)x-=l[i][k2]*l[j][k2];if(i==j){pivot=std::min(pivot,x);assert(x>0);l[i][j]=std::sqrt(x);}else l[i][j]=x/l[j][j];}}
        ++count;
    }
    for(unsigned n:{6u,9u,12u}){
        CloneCovariance p{};double ref[12][12]={};for(unsigned i=0;i<n;++i)p.p[i][i]=ref[i][i]=.01;
        float w[3]={1,-2,3};float dt=.005f;CloneProcessNoise q{};CloneTransition f{};ClonePropagationScratch s{};
        assert(clonePhysicalNoise(w,dt,1e-5f,1e-7f,q)&&cloneTransition(w,dt,f));double qr[6][6]={};reference(w,dt,1e-5f,1e-7f,qr);
        double F[12][12]={};for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n;++j)F[i][j]=i<3?(j<6?f.g[i][j]:0):double(i==j);
        for(int step=0;step<3000;++step){assert(propagateCloneBlocks(p,n,f,q,s));double tmp[12][12]={},next[12][12]={};for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n;++j)for(unsigned k=0;k<n;++k)tmp[i][j]+=F[i][k]*ref[k][j];double e=0,z=0;for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n;++j){for(unsigned k=0;k<n;++k)next[i][j]+=tmp[i][k]*F[j][k];if(i<6&&j<6)next[i][j]+=qr[i][j];e+=std::pow(p.p[i][j]-next[i][j],2);z+=next[i][j]*next[i][j];}drift=std::max(drift,std::sqrt(e/z));std::memcpy(ref,next,sizeof ref);}
    }
    const float zero[3]={},nan[3]={NAN,0,0},fast[3]={11,0,0};CloneProcessNoise q{};assert(clonePhysicalNoise(zero,.1f,0,0,q));for(auto& row:q.q)for(float x:row)assert(x==0);
    assert(clonePhysicalNoise(zero,.1f,1,1,q));const auto saved=q;
    assert(!clonePhysicalNoise(nan,.1f,1,1,q)&&!clonePhysicalNoise(fast,.1f,1,1,q)&&!clonePhysicalNoise(zero,0,1,1,q)&&!clonePhysicalNoise(zero,.1f,-1,1,q)&&!clonePhysicalNoise(zero,.1f,1,INFINITY,q)&&!clonePhysicalNoise(zero,.001f,0,1e-38f,q));assert(std::memcmp(&q,&saved,sizeof q)==0);
    assert(worst<1e-6&&drift<.002);std::printf("cases=%u steps=9000 max_block_rel=%.9g min_normalized_pivot=%.9g max_propagation_rel=%.9g Q_bytes=%zu\n",count,worst,pivot,drift,sizeof q);
}
