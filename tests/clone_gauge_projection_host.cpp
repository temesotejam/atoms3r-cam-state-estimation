#include "clone_gauge_projection.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <algorithm>
#include <limits>
using namespace ase;
static uint32_t rng=0x83a912cd;
static double sample(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return double(rng)/4294967296.0*2-1;}
static void rotation(double (&r)[3][3]){
    double w=sample(),x=sample(),y=sample(),z=sample();
    double n=std::sqrt(w*w+x*x+y*y+z*z);w/=n;x/=n;y/=n;z/=n;
    r[0][0]=1-2*(y*y+z*z);r[0][1]=2*(x*y-w*z);r[0][2]=2*(x*z+w*y);
    r[1][0]=2*(x*y+w*z);r[1][1]=1-2*(x*x+z*z);r[1][2]=2*(y*z-w*x);
    r[2][0]=2*(x*z-w*y);r[2][1]=2*(y*z+w*x);r[2][2]=1-2*(x*x+y*y);
}
int main(){
    double peak=0, leakage=0, idem=0;unsigned accepted=0,rejected=0;
    const double scales[]={1e-12,1,1e12};
    for(unsigned trial=0;trial<1800;++trial){
        double a[3][3],b[3][3],u[6][3];rotation(a);rotation(b);
        float n[6][3],h[3][6],original[3][6];
        unsigned rank=1+trial%3;double scale=scales[(trial/3)%3];
        for(unsigned i=0;i<6;++i)for(unsigned j=0;j<3;++j){
            u[i][j]=(i<3?a[i][j]:b[i-3][j])/std::sqrt(2.0);
            n[i][j]=float(scale*u[i][j]);
        }
        for(auto& row:h)for(float& x:row)x=float(100*sample());
        std::memcpy(original,h,sizeof h);
        assert(projectCloneGauge(h,rank,n));++accepted;
        double den=0,num=0,leak=0;
        for(unsigned i=0;i<rank;++i){
            double d[3]={},v[3]={};
            for(unsigned j=0;j<3;++j)for(unsigned k=0;k<6;++k){d[j]+=original[i][k]*u[k][j];v[j]+=h[i][k]*u[k][j];}
            for(double x:v)leak+=x*x;
            for(unsigned k=0;k<6;++k){double ref=original[i][k];for(unsigned j=0;j<3;++j)ref-=d[j]*u[k][j];
                double e=h[i][k]-ref;num+=e*e;den+=double(original[i][k])*original[i][k];}
        }
        peak=std::max(peak,std::sqrt(num/den));leakage=std::max(leakage,std::sqrt(leak/den));
        for(unsigned i=rank;i<3;++i)assert(std::memcmp(h[i],original[i],sizeof h[i])==0);
        float once[3][6];std::memcpy(once,h,sizeof h);assert(projectCloneGauge(h,rank,n));
        double e2=0;for(unsigned i=0;i<rank;++i)for(unsigned k=0;k<6;++k){double e=h[i][k]-once[i][k];e2+=e*e;}
        idem=std::max(idem,std::sqrt(e2/den));
        // Exact duplicate columns, or near dependence below the provisional rank gate.
        for(unsigned i=0;i<6;++i)n[i][2]=n[i][0]+float((trial%2?1e-6:0)*scale*u[i][2]);
        std::memcpy(once,h,sizeof h);assert(!projectCloneGauge(h,rank,n));
        assert(std::memcmp(once,h,sizeof h)==0);++rejected;
    }
    for(unsigned fault=0;fault<6;++fault){
        float n[6][3]={},h[3][6]={},before[3][6];for(unsigned i=0;i<3;++i)n[i][i]=1;
        unsigned rank=3;
        if(fault==0)n[0][0]=std::numeric_limits<float>::quiet_NaN();
        if(fault==1)n[0][0]=std::numeric_limits<float>::infinity();
        if(fault==2)std::memset(n,0,sizeof n);
        if(fault==3)h[0][0]=std::numeric_limits<float>::quiet_NaN();
        if(fault==4)rank=0;
        if(fault==5)rank=4;
        std::memcpy(before,h,sizeof h);assert(!projectCloneGauge(h,rank,n));assert(std::memcmp(before,h,sizeof h)==0);++rejected;
    }
    assert(peak<1e-6&&leakage<1e-6&&idem<1e-6);
    std::printf("accepted=%u rejected=%u max_relative_error=%.9g max_leakage=%.9g max_idempotence=%.9g\n",accepted,rejected,peak,leakage,idem);
}
