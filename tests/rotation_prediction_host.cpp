#include "rotation_prediction.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace ase;
static Quat axis(float a,int i){float s=std::sin(a/2);return {std::cos(a/2),i==0?s:0,i==1?s:0,i==2?s:0};}
static void close(float a,float b,float eps=0.0002f){assert(std::fabs(a-b)<eps);}
// Independent double-precision vector reference, sequential axis rotations.
struct D {double x,y,z;};
static D turn(D p,double a,int i){double c=std::cos(a),s=std::sin(a);if(i==0)return {p.x,c*p.y-s*p.z,s*p.y+c*p.z};if(i==1)return {c*p.x+s*p.z,p.y,-s*p.x+c*p.z};return {c*p.x-s*p.y,s*p.x+c*p.y,p.z};}
int main(){
    const Quat id={1,0,0,0};RotationPrediction p;float u=0,v=0;int x=0,y=0;
    assert(p.build(id,id,id,145,140,79.5f,59.5f));assert(p.patch(30,40,160,120,x,y)&&x==30&&y==40);
    assert(p.build(id,axis(0.1f,1),id,145,140,79.5f,59.5f));assert(p.project(79.5f,59.5f,u,v));close(u,79.5f-145*std::tan(0.1f));close(v,59.5f);
    double maxerr=0;unsigned n=0;
    for(int k=-6;k<=6;++k)for(int j=-6;j<=6;++j){
        const float a=k*0.025f,b=j*0.025f,c=0.4f;
        assert(p.build(axis(a,0),axis(b,1),axis(c,2),145,140,79.5f,59.5f));
        for(int yy=15;yy<120;yy+=30)for(int xx=15;xx<160;xx+=30){
            D r={(xx-79.5)/145,(yy-59.5)/140,1};
            r=turn(turn(turn(turn(r,-c,2),a,0),-b,1),c,2);
            assert(p.project(xx,yy,u,v));double e=std::hypot(u-(145*r.x/r.z+79.5),v-(140*r.y/r.z+59.5));
            if(e>maxerr)maxerr=e;
            assert(e<0.0002);++n;
        }
    }
    assert(!p.build(id,id,id,0,140,79.5f,59.5f));assert(!p.project(0,0,u,v));
    assert(p.build(id,axis(3.14159265f,1),id,145,140,79.5f,59.5f));assert(!p.project(79.5f,59.5f,u,v));
    assert(p.build(id,axis(0.8f,1),id,145,140,79.5f,59.5f));assert(!p.patch(30,40,160,120,x,y));
    RotationHistory<4> h;Quat q;assert(!h.sample(0,5000,q));assert(h.push(0,id));assert(!h.push(0,id));
    Quat neg=axis(0.1f,1);neg={-neg.w,-neg.x,-neg.y,-neg.z};assert(h.push(5000,neg));
    assert(h.sample(2500,5000,q));close(std::fabs(q.y),std::sin(0.025f));assert(!h.sample(2500,4999,q));
    assert(!h.sample(5001,5000,q));assert(h.push(10000,id));assert(h.push(15000,id));assert(h.push(20000,id));
    assert(!h.sample(0,5000,q));assert(h.sample(5000,0,q));assert(h.sample(17500,5000,q));
    assert(!h.push(25000,{0,0,0,0}));assert(!h.push(25000,{std::numeric_limits<float>::infinity(),0,0,0}));
    assert(h.push(25000,axis(1,0)));assert(!h.sample(22500,5000,q));h.clear();assert(!h.sample(25000,5000,q));
    // Compare NLERP with analytic constant angular velocity at subintervals.
    double worst=0;RotationHistory<2> m;assert(m.push(0,id));assert(m.push(5000,axis(0.062831853f,1)));
    for(int t=0;t<=5000;t+=25){assert(m.sample(t,5000,q));double e=std::fabs(2*std::atan2(double(q.y),double(q.w))-0.062831853*t/5000);if(e>worst)worst=e;}
    std::printf("PASS %u projections max error %.9f px; NLERP max %.9f deg; history128 %zu B; H %zu B\n",n,maxerr,worst*180/3.141592653589793,sizeof(RotationHistory<128>),sizeof(RotationPrediction));
}
