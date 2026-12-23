#include "clone_visual_jacobian.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <limits>
#include <algorithm>
using M=double[3][3];
void mul(const M& a,const M& b,M& o){for(int i=0;i<3;++i)for(int j=0;j<3;++j){o[i][j]=0;for(int k=0;k<3;++k)o[i][j]+=a[i][k]*b[k][j];}}
void tr(const M& a,M& o){for(int i=0;i<3;++i)for(int j=0;j<3;++j)o[i][j]=a[j][i];}
void rot(double x,double y,double z,M& o){
    M a={{1,0,0},{0,cos(x),-sin(x)},{0,sin(x),cos(x)}};
    M b={{cos(y),0,sin(y)},{0,1,0},{-sin(y),0,cos(y)}};
    M c={{cos(z),-sin(z),0},{sin(z),cos(z),0},{0,0,1}},t;
    mul(a,b,t);mul(t,c,o);
}
void relative(const M& r0,const M& r1,const M& c,M& d){M t,u,v,w;tr(r1,t);tr(c,u);mul(t,r0,v);mul(c,v,w);mul(w,u,d);}
int main(){
    std::mt19937 rng(69001);std::uniform_real_distribution<double> u(-3,3);
    double maxErr=0,maxGauge=0;unsigned checks=0;
    for(int n=0;n<1200;++n){
        M r0,r1,c,d,dt;rot(u(rng),u(rng),u(rng),r0);rot(u(rng),u(rng),u(rng),r1);rot(u(rng),u(rng),u(rng),c);relative(r0,r1,c,d);tr(d,dt);
        ase::CloneVisualLinearization l{};for(int i=0;i<3;++i)for(int j=0;j<3;++j){l.d[i][j]=float(d[i][j]);l.c[i][j]=float(c[i][j]);}
        float b[3][4];for(auto& row:b)for(float& x:row)x=float(u(rng));unsigned rank=1+n%3;ase::CloneVisualRows out{};
        assert(ase::cloneVisualRows(l,b,rank,out));assert(out.rank==rank);checks+=2;
        for(unsigned i=0;i<3;++i){assert(out.z[i]==(i<rank?b[i][3]:0));++checks;}
        for(int col=0;col<6;++col){
            constexpr double e=1e-6;double v[2][3]={};
            for(int s=0;s<2;++s){double a[3]={};a[col%3]=(s?e:-e);M inc,p,dnew,err;rot(a[0],a[1],a[2],inc);
                if(col<3){mul(r0,inc,p);relative(p,r1,c,dnew);}else{mul(r1,inc,p);relative(r0,p,c,dnew);}
                mul(dnew,dt,err);v[s][0]=(err[2][1]-err[1][2])*.5;v[s][1]=(err[0][2]-err[2][0])*.5;v[s][2]=(err[1][0]-err[0][1])*.5;
            }
            for(unsigned i=0;i<3;++i){double ref=0;if(i<rank)for(int k=0;k<3;++k)ref+=b[i][k]*(v[1][k]-v[0][k])/(2*e);double err=std::fabs(out.h[i][col]-ref);maxErr=std::max(maxErr,err);assert(err<5e-6);++checks;}
        }
        for(unsigned i=0;i<rank;++i)for(int j=0;j<3;++j){double val=0;for(int k=0;k<3;++k)val+=out.h[i][k]*r0[j][k]+out.h[i][k+3]*r1[j][k];maxGauge=std::max(maxGauge,std::fabs(val));assert(std::fabs(val)<5e-6);++checks;}
        // Invalid rank / reflection / nonfinite active row leave output intact.
        auto old=out;auto bad=l;for(int i=0;i<3;++i)bad.d[i][0]=-bad.d[i][0];
        assert(!ase::cloneVisualRows(bad,b,rank,out));assert(!ase::cloneVisualRows(l,b,0,out));assert(!ase::cloneVisualRows(l,b,4,out));b[0][0]=std::numeric_limits<float>::infinity();assert(!ase::cloneVisualRows(l,b,rank,out));checks+=4;
        assert(out.rank==old.rank);++checks;for(int i=0;i<3;++i){assert(out.z[i]==old.z[i]);++checks;for(int j=0;j<6;++j){assert(out.h[i][j]==old.h[i][j]);++checks;}}
    }
    std::printf("cases=1200 checks=%u max_error=%.9g max_gauge=%.9g snapshot=%zu rows=%zu\n",checks,maxErr,maxGauge,sizeof(ase::CloneVisualLinearization),sizeof(ase::CloneVisualRows));
}
