#include "rotation_robust_map.hpp"
#include <array>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace ase;
using V=std::array<double,3>;
static const double D=180/std::acos(-1.0),prior=.12/D;
static uint32_t seed=41001;
static double rnd(){seed=seed*1664525u+1013904223u;return seed/4294967296.0;}
static double normal(){const double u=rnd(),v=rnd();return std::sqrt(-2*std::log(std::max(u,1e-12)))*std::cos(2*std::acos(-1.0)*v);}
static V rot(V p,V w){
    const double a=std::sqrt(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);if(!a)return p;
    for(auto& x:w)x/=a;
    const double c=std::cos(a),s=std::sin(a),d=p[0]*w[0]+p[1]*w[1]+p[2]*w[2];
    const V q={{w[1]*p[2]-w[2]*p[1],w[2]*p[0]-w[0]*p[2],w[0]*p[1]-w[1]*p[0]}};
    for(unsigned i=0;i<3;++i)p[i]=c*p[i]+s*q[i]+(1-c)*d*w[i];
    return p;
}
static bool has(const char* name,const char* part){return std::strstr(name,part)!=nullptr;}
static double err(const RotationMapObservation& a,V w){double e=0;for(unsigned i=0;i<3;++i){const double d=(a.delta[i]-w[i])*D;e+=d*d;}return e;}
static bool ok(const RotationMapObservation& a){return a.status==RotationMapStatus::candidate;}
int main(){
    const char* names[]={"pure_rotation","mixed_common","mixed_vary","mixed_gradient","outliers_4","mixed_common_outliers_4","mixed_vary_outliers_4","outliers_8","coherent_scene_rotation","prior_mismatch","narrow","gaussian"};
    unsigned checks=0;
    for(const char* name:names){
        unsigned accepted[3]={},badAccepted[3]={},diff=0,work=0,robustWork=0,badSelected=0;
        double sum[4]={};
        for(unsigned k=0;k<500;++k){
            V w={{prior*normal(),prior*normal(),prior*normal()}},t={{0,0,0}};
            if(!std::strncmp(name,"mixed",5))t={{(rnd()-.5)*.04,(rnd()-.5)*.04,0}};
            if(has(name,"gradient"))t={{.02,0,0}};
            const unsigned nBad=has(name,"outliers_4")?4:has(name,"outliers_8")?8:0;
            if(has(name,"coherent"))w={{0,0,0}};
            if(has(name,"prior_mismatch"))w={{0,0,.6/D}};
            const V apparent=has(name,"coherent")?V{{0,0,.3/D}}:w;
            unsigned order[16];for(unsigned i=0;i<16;++i)order[i]=i;
            for(int i=15;i>0;--i)std::swap(order[i],order[unsigned(rnd()*(i+1))]);
            unsigned bad=0;for(unsigned i=0;i<nBad;++i)bad|=1u<<order[i];
            RotationMapInput in{};in.refStamp=100000;in.stamp=200000;in.epoch=7;
            in.fx=in.fy=145;in.cx=79.5f;in.cy=59.5f;in.count=16;
            const double spread=has(name,"narrow")?.25:1;
            for(unsigned i=0;i<16;++i){
                const double x=(40*(double(i%4)-1.5)*spread+rnd()-.5)/145;
                const double y=(30*(double(i/4)-1.5)*spread+rnd()-.5)/145;
                const double z=has(name,"vary")?.5+1.5*rnd():has(name,"gradient")?1/(1+1.1*y):1;
                const V p=rot(rot({{x*z,y*z,z}},{{-.08,.05,-.03}}),{{.08,-.05,.03}});
                V q=rot(p,apparent);for(unsigned j=0;j<3;++j)q[j]+=t[j];
                double u=145*q[0]/q[2]+79.5,v=145*q[1]/q[2]+59.5;
                if(has(name,"gaussian")){u+=normal()/std::sqrt(12.0);v+=normal()/std::sqrt(12.0);}
                else {u=std::floor(u)+.5;v=std::floor(v)+.5;}
                if(bad&(1u<<i)){u+=4;v-=3;}
                in.points[i]={float(145*x+79.5),float(145*y+59.5),float(u),float(v)};
            }
            const auto a=estimateRotationMap(in);const auto b=estimateRobustRotationMap(in);
            const auto c=ok(a)?a:b.observation; // experimental cascade, not production
            const RotationMapObservation obs[3]={a,b.observation,c};
            sum[0]+=err(RotationMapObservation{},w);
            for(unsigned i=0;i<3;++i){
                const auto& o=obs[i];const double e=err(o,w);sum[i+1]+=e;
                assert(std::isfinite(e));++checks;
                if(ok(o)){++accepted[i];badAccepted[i]+=e>.04;assert(o.count>=10&&o.fresh(200000,7,0));++checks;}
            }
            if(ok(b.observation)&&(b.selectedMask&bad))++badSelected;
            if(ok(c)!=ok(b.observation)||c.delta[0]!=b.observation.delta[0]||c.delta[1]!=b.observation.delta[1]||c.delta[2]!=b.observation.delta[2])++diff;
            assert(b.fitAttempts<=5);++checks;
            robustWork+=b.fitAttempts;work+=1+(ok(a)?0:b.fitAttempts);
        }
        if(!std::strcmp(name,"pure_rotation"))assert(accepted[1]>450);
        if(!std::strcmp(name,"outliers_4"))assert(accepted[1]>accepted[0]&&sum[2]<sum[0]);
        if(!std::strcmp(name,"narrow"))assert(accepted[1]==0);
        if(!std::strcmp(name,"coherent_scene_rotation"))assert(badAccepted[1]>0);
        std::printf("%s rmse %.6f %.6f %.6f %.6f accepted %u %u %u badAccepted %u %u %u diff %u badSelected %u fits %u %u\n",name,std::sqrt(sum[0]/500),std::sqrt(sum[1]/500),std::sqrt(sum[2]/500),std::sqrt(sum[3]/500),accepted[0],accepted[1],accepted[2],badAccepted[0],badAccepted[1],badAccepted[2],diff,badSelected,robustWork,work);
    }
    std::printf("PASS %u invariant checks; seed final %u\n",checks,seed);
}
