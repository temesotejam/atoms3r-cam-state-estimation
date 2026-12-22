#include "rotation_map_observation.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace ase;
// Independent double normal equations + pivoted Gauss-Jordan, not the target factor.
static void oracle(const RotationMapInput& in,double (&z)[6][10]) {
    const double prior=.12*3.14159265358979323846/180.;
    for(unsigned k=0;k<in.count;++k){
        const auto& p=in.points[k];
        double x=(double(p.u)-in.cx)/in.fx,y=(double(p.v)-in.cy)/in.fy;
        double a[2][6]={{-in.fx*x*y,in.fx*(1+x*x),-in.fx*y,in.fx,0,-in.fx*x},
                         {-in.fy*(1+y*y),in.fy*x*y,in.fy*x,0,in.fy,-in.fy*y}};
        double b[2]={double(p.mU)-p.u,double(p.mV)-p.v};
        for(unsigned k2=0;k2<2;++k2)for(unsigned i=0;i<6;++i){
            for(unsigned j=0;j<6;++j)z[i][j]+=12*a[k2][i]*a[k2][j];
            z[i][6]+=12*a[k2][i]*b[k2];}
    }
    for(unsigned i=0;i<3;++i){z[i][i]+=1/(prior*prior);z[i][7+i]=1;}
    for(unsigned k=0;k<6;++k){unsigned p=k;
        for(unsigned i=k+1;i<6;++i)if(std::fabs(z[i][k])>std::fabs(z[p][k]))p=i;
        assert(std::fabs(z[p][k])>1e-12);
        for(unsigned j=0;j<10;++j){double t=z[k][j];z[k][j]=z[p][j];z[p][j]=t;}
        const double d=z[k][k];for(unsigned j=0;j<10;++j)z[k][j]/=d;
        for(unsigned i=0;i<6;++i)if(i!=k){double m=z[i][k];for(unsigned j=0;j<10;++j)z[i][j]-=m*z[k][j];}
    }
}
static uint32_t seed=45001;
static float rand01(){seed=1664525u*seed+1013904223u;return float(seed>>8)/16777216.f;}
static RotationMapInput sample(unsigned count){
    RotationMapInput in{};in.refStamp=100000;in.stamp=200000;in.epoch=7;
    in.fx=145;in.fy=152;in.cx=79.5f;in.cy=59.5f;in.count=count;
    for(unsigned i=0;i<count;++i){unsigned j=(i*5)%16;
        float u=in.cx+40*(float(j%4)-1.5f)+rand01()-.5f;
        float v=in.cy+30*(float(j/4)-1.5f)+rand01()-.5f;
        in.points[i]={u,v,u+1+(.4f*rand01()-.2f),v-.5f+(.4f*rand01()-.2f)};
    }return in;
}
int main(){
    double maxDelta=0,maxCov=0;unsigned checks=0;
    for(unsigned k=0;k<2000;++k){auto in=sample(10+k%7);auto o=estimateRotationMap(in);
        assert(o.status==RotationMapStatus::candidate);++checks;
        assert(o.fresh(250000,7,50000)&&!o.fresh(250001,7,50000)&&!o.fresh(199999,7,50000)&&!o.fresh(200000,8,50000));++checks;
        double z[6][10]={};oracle(in,z);
        for(unsigned i=0;i<3;++i){double d=std::fabs(o.delta[i]-z[i][6]);if(d>maxDelta)maxDelta=d;assert(d<2e-6);++checks;
            for(unsigned j=0;j<3;++j){double c=std::fabs(o.cov[i][j]-z[i][7+j]);if(c>maxCov)maxCov=c;assert(c<1e-9);++checks;}}
    }
    auto in=sample(16);for(unsigned i=0;i<16;++i){in.points[i].mU=in.points[i].u;in.points[i].mV=in.points[i].v;}
    auto o=estimateRotationMap(in);assert(o.status==RotationMapStatus::candidate&&o.cost==0&&o.delta[2]==0);++checks;
    in.points[0].mU+=20;o=estimateRotationMap(in);assert(o.status==RotationMapStatus::gate&&!o.fresh(in.stamp,7,50000)&&o.delta[0]==0&&o.cov[0][0]==0);++checks;
    in=sample(16);in.points[0].u=std::numeric_limits<float>::quiet_NaN();assert(estimateRotationMap(in).status==RotationMapStatus::invalid);++checks;
    in=sample(16);in.count=17;assert(estimateRotationMap(in).status==RotationMapStatus::invalid);++checks;
    in=sample(16);in.stamp=in.refStamp;assert(estimateRotationMap(in).status==RotationMapStatus::invalid);++checks;
    in=sample(16);in.stamp=in.refStamp+140001;assert(estimateRotationMap(in).status==RotationMapStatus::invalid);++checks;
    in=sample(9);assert(estimateRotationMap(in).status==RotationMapStatus::spread);++checks;
    in=sample(16);for(auto& p:in.points)p={80,60,80,60};assert(estimateRotationMap(in).status==RotationMapStatus::spread);++checks;
    std::printf("PASS %u checks; max delta %.9g rad; max cov %.9g rad^2; input %zu B, output %zu B\n",checks,maxDelta,maxCov,sizeof(RotationMapInput),sizeof(RotationMapObservation));
}
