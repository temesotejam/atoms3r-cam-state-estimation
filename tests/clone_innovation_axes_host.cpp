#include "clone_innovation_axes.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <limits>
using ase::cloneInnovationAxes;
int main(){
    std::mt19937 gen(0x89c03a19u);
    std::uniform_real_distribution<double> u(-1,1);
    double maxerr=0,maxmix=0; unsigned accepted=0,rejected=0;
    for(unsigned rank=1;rank<=3;++rank) for(unsigned k=0;k<2000;++k){
        double O[3][3]={{1,0,0},{0,1,0},{0,0,1}};
        for(unsigned i=0;i<rank;++i) for(unsigned j=i+1;j<rank;++j){
            const double a=3.141592653589793*u(gen),c=std::cos(a),s=std::sin(a);
            for(unsigned l=0;l<rank;++l){double x=O[i][l],y=O[j][l];O[i][l]=c*x-s*y;O[j][l]=s*x+c*y;}
        }
        double d[3],raw[3],f[3][3],cov[3][3]={};
        for(unsigned i=0;i<3;++i){d[i]=std::pow(10.,2+u(gen));raw[i]=2*u(gen);for(double &x:f[i])x=.5*u(gen);}
        for(unsigned i=0;i<rank;++i)for(unsigned j=0;j<rank;++j){cov[i][j]=(i==j?1.:0.);for(unsigned l=0;l<3;++l)cov[i][j]+=f[i][l]*f[j][l];}
        float b[3][3]={},s[3][3]={},z[3]={},b0[3][3]={},s0[3][3]={},z0[3]={};
        for(unsigned i=0;i<rank;++i){
            b0[i][i]=float(d[i]);z0[i]=float(raw[i]);
            for(unsigned j=0;j<rank;++j){b[i][j]=float(O[i][j]*d[j]);z[i]+=float(O[i][j]*raw[j]);s0[i][j]=float(cov[i][j]);}
        }
        for(unsigned i=0;i<rank;++i)for(unsigned j=0;j<=i;++j){double x=0;for(unsigned l=0;l<rank;++l)for(unsigned m=0;m<rank;++m)x+=O[i][l]*cov[l][m]*O[j][m];s[i][j]=s[j][i]=float(x);}
        const auto a=cloneInnovationAxes(b,s,z,rank),base=cloneInnovationAxes(b0,s0,z0,rank);
        assert(a.mask==((1u<<rank)-1)&&a.mask==base.mask);
        for(unsigned i=0;i<3;++i){if(i>=rank){assert(a.z[i]==0);++rejected;continue;}
            const double ref=raw[i]/std::sqrt(cov[i][i]);
            const double e=std::fabs(a.z[i]-ref),m=std::fabs(a.z[i]-base.z[i]);
            if(e>maxerr)maxerr=e;
            if(m>maxmix)maxmix=m;
            assert(e<2e-5 && m<2e-5);++accepted;
        }
    }
    float b[3][3]={{10,10,0},{10,10,0},{0,0,0}},s[3][3]={{1,0,0},{0,1,0},{0,0,1}},z[3]={1,2,3};
    assert(cloneInnovationAxes(b,s,z,1).mask==0);
    assert(cloneInnovationAxes(b,s,z,2).mask==0);
    b[0][0]=.1f;b[0][1]=0;assert(cloneInnovationAxes(b,s,z,1).mask==0);
    b[0][0]=10;assert(cloneInnovationAxes(b,s,z,1).mask==1);
    assert(cloneInnovationAxes(b,s,z,0).mask==0);
    z[0]=std::numeric_limits<float>::quiet_NaN();assert(cloneInnovationAxes(b,s,z,1).mask==0);
    z[0]=1;s[0][0]=-1;assert(cloneInnovationAxes(b,s,z,1).mask==0);
    std::printf("accepted=%u rejected=%u max_ref=%.9g max_mix=%.9g output=%zu\n",accepted,rejected,maxerr,maxmix,sizeof(ase::InnovationAxes));
}
