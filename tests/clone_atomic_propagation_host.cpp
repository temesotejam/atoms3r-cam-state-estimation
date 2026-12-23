#include "clone_atomic_propagation.hpp"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <cstdio>
#include <limits>
using namespace ase;
static double angle(Quat q,const double* v){
    const double a=q.w*v[0]+q.x*v[1]+q.y*v[2]+q.z*v[3];
    const double n=std::sqrt(double(q.w)*q.w+double(q.x)*q.x+double(q.y)*q.y+double(q.z)*q.z);
    return 2*std::acos(std::min(1.,std::abs(a)/n));
}
static void refStep(double* q,Vec3 g,Vec3 b,double dt){
    const double x=double(g.x-b.x)*dt,y=double(g.y-b.y)*dt,z=double(g.z-b.z)*dt;
    const double t=std::sqrt(x*x+y*y+z*z),s=t?std::sin(t/2)/t:.5,c=std::cos(t/2);
    const double a=s*x,d=s*y,e=s*z;
    const double p[4]={q[0]*c-q[1]*a-q[2]*d-q[3]*e,q[0]*a+q[1]*c+q[2]*e-q[3]*d,
        q[0]*d-q[1]*e+q[2]*c+q[3]*a,q[0]*e+q[1]*d-q[2]*a+q[3]*c};
    double n=0;for(double v:p)n+=v*v;n=std::sqrt(n);
    for(unsigned i=0;i<4;++i)q[i]=p[i]/n;
}
static void dense(double (&p)[12][12],unsigned n,const CloneAtomicScratch& w){
    double f[12][12]={},a[12][12]={},b[12][12]={};
    for(unsigned i=0;i<n;++i)f[i][i]=1;
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<6;++j)f[i][j]=w.f.g[i][j];
    for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n;++j)for(unsigned k=0;k<n;++k)a[i][j]+=f[i][k]*p[k][j];
    for(unsigned i=0;i<n;++i)for(unsigned j=0;j<n;++j){
        for(unsigned k=0;k<n;++k)b[i][j]+=a[i][k]*f[j][k];
        if(i<6&&j<6)b[i][j]+=w.noise.q[i][j];
    }
    std::memcpy(p,b,sizeof b);
}
int main(){
    constexpr uint64_t base=(uint64_t(1)<<54)+17;
    const Vec3 bias={.03f,-.02f,.01f};
    CloneAtomicScratch w{};unsigned steps=0,rejected=0;double maxAngle=0,maxRel=0;
    for(unsigned n:{6u,9u,12u}){
        Quat q={1,0,0,0};CloneLifecycle clock;assert(clock.reset(1));assert(clock.advance(base));
        CloneCovariance p{};for(unsigned i=0;i<6;++i)p.p[i][i]=.01f*(i+1);
        if(n>=9)assert(augmentClone(p,6));
        if(n==12)assert(augmentClone(p,9));
        double ref[12][12]={},dq[4]={1,0,0,0};
        for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)ref[i][j]=p.p[i][j];
        const CloneCovariance initial=p;
        uint64_t now=base;
        for(unsigned k=0;k<3000;++k){
            const uint64_t du=(k%4==0?1000:k%4==1?2500:k%4==2?5000:20000);
            const float a=float(k%71)*.17f;
            const Vec3 g={17*std::sin(a)+bias.x,12*std::cos(a)+bias.y,6*std::sin(a*.7f)+bias.z};
            const auto before=p;const auto prev=q;
            auto reject=[&](uint64_t s,uint64_t e,Vec3 gyro,float sg,float sb,unsigned dim){
                assert(!propagateCloneAtomic(q,p,dim,clock,s,e,gyro,bias,sg,sb,w));
                assert(std::memcmp(&p,&before,sizeof p)==0&&std::memcmp(&q,&prev,sizeof q)==0&&clock.time()==now);++rejected;
            };
            if(k%100==0){
                reject(now,now,g,1e-5f,1e-7f,n);
                reject(now+1,now+du,g,1e-5f,1e-7f,n);
                reject(now,now-1,g,1e-5f,1e-7f,n);
                reject(now,now+20001,g,1e-5f,1e-7f,n);
                reject(now,now+du,g,-1,1e-7f,n);
                reject(now,now+du,g,1e-5f,-1,n);
                reject(now,now+du,{1e6f,0,0},1e-5f,1e-7f,n);
                reject(now,now+du,{std::numeric_limits<float>::quiet_NaN(),0,0},1e-5f,1e-7f,n);
                reject(now,now+du,g,1e-5f,1e-7f,7);
            }
            assert(propagateCloneAtomic(q,p,n,clock,now,now+du,g,bias,1e-5f,1e-7f,w));
            now+=du;assert(clock.time()==now);++steps;
            refStep(dq,g,bias,double(du)*1e-6);dense(ref,n,w);
            maxAngle=std::max(maxAngle,angle(q,dq));
            double err=0,scale=0;
            for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j){
                const double e=p.p[i][j]-ref[i][j];err+=e*e;scale+=ref[i][j]*ref[i][j];
                assert(p.p[i][j]==p.p[j][i]);
                if(i>=6&&j>=6)assert(p.p[i][j]==initial.p[i][j]);
                if(i>=n||j>=n)assert(p.p[i][j]==0);
            }
            maxRel=std::max(maxRel,std::sqrt(err/scale));
        }
    }
    // Late numerical rejection: Q is finite, but bias variance addition overflows.
    {CloneLifecycle c;assert(c.advance(base));Quat q={1,0,0,0};CloneCovariance p{};
     p.p[3][3]=std::numeric_limits<float>::max();const auto old=p;const auto prev=q;
     assert(!propagateCloneAtomic(q,p,6,c,base,base+20000,bias,bias,0,std::numeric_limits<float>::max(),w));
     assert(std::memcmp(&p,&old,sizeof p)==0&&std::memcmp(&q,&prev,sizeof q)==0&&c.time()==base);++rejected;}
    // Zero rate analytic Q and shared clock controls the real pending ticket age.
    {CloneLifecycle c;assert(c.reset(1));assert(c.advance(base));CloneTicket ticket{};
     assert(c.begin(1,1,base,0,1,ticket)==CloneBegin::seed);
     Quat q={1,0,0,0};CloneCovariance p{};
     for(unsigned i=0;i<3;++i)assert(propagateCloneAtomic(q,p,9,c,base+i*20000,base+(i+1)*20000,bias,bias,2e-4f,3e-5f,w));
     assert(c.finish(ticket,true,true,1,0,1)==CloneFinish::invalidate);
     const double dt=.06;assert(std::abs(p.p[0][0]-(2e-4*dt+3e-5*dt*dt*dt/3))<1e-10);
     assert(std::abs(p.p[0][3]+3e-5*dt*dt/2)<1e-12);
     assert(std::abs(p.p[3][3]-3e-5*dt)<1e-12);}
    assert(maxAngle<1e-4&&maxRel<2e-4);
    std::printf("steps=%u rejected=%u maxAngleRad=%.9g maxRelativeCov=%.9g scratch=%zu\n",steps,rejected,maxAngle,maxRel,sizeof w);
}
