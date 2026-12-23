#include "clone_atomic_propagation.hpp"
#include "clone_visual_commit.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
using namespace ase;
// Test-only owner. Deliberately does not implement worker synchronization.
static double yaw(Quat q){return 2*std::atan2(double(q.z),double(q.w));}
static double wrap(double x){return std::atan2(std::sin(x),std::cos(x));}
static void rotation(Quat q,float (&r)[3][3]){
    const float w=q.w,x=q.x,y=q.y,z=q.z;
    r[0][0]=1-2*(y*y+z*z);r[0][1]=2*(x*y-w*z);r[0][2]=2*(x*z+w*y);
    r[1][0]=2*(x*y+w*z);r[1][1]=1-2*(x*x+z*z);r[1][2]=2*(y*z-w*x);
    r[2][0]=2*(x*z-w*y);r[2][1]=2*(y*z+w*x);r[2][2]=1-2*(x*x+y*y);
}
static CloneVisualSnapshot snapshot(CloneTicket t,Quat ref,Quat obs){
    CloneVisualSnapshot s{};s.ticket=t;
    // Nonidentity IMU->camera: +90 deg about x.
    const float c[3][3]={{1,0,0},{0,0,-1},{0,1,0}};
    float a[3][3],b[3][3],rel[3][3]={};
    rotation(ref,a);rotation(obs,b);
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        for(unsigned k=0;k<3;++k)rel[i][j]+=b[k][i]*a[k][j];
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        s.linearization.c[i][j]=c[i][j];
        for(unsigned k=0;k<3;++k)for(unsigned l=0;l<3;++l)
            s.linearization.d[i][j]+=c[i][k]*rel[k][l]*c[j][l];
    }
    assert(cloneVisualRotationValid(s.linearization.d));
    return s;
}
static void checkP(const CloneCovariance& p,unsigned n){
    // Jittered double Cholesky: singular exact clones are legitimate.
    // This is a numerical tolerance check, not a proof of exact PSD.
    double scale=0,l[12][12]={};
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j){
        assert(std::isfinite(p.p[i][j])&&p.p[i][j]==p.p[j][i]);
        if(i>=n||j>=n)assert(p.p[i][j]==0);
        if(i==j){assert(p.p[i][i]>=0);scale=std::max(scale,double(p.p[i][i]));}
    }
    for(unsigned i=0;i<n;++i)for(unsigned j=0;j<=i;++j){
        double v=p.p[i][j]+(i==j?1e-5*scale+1e-10:0);
        for(unsigned k=0;k<j;++k)v-=l[i][k]*l[j][k];
        if(i==j){assert(v>0);l[i][j]=std::sqrt(v);}else l[i][j]=v/l[j][j];
    }
}
struct Summary { double angle,bias; CloneCovariance p; };
static Summary run(float initialYawVar){
    constexpr uint64_t base=(uint64_t(1)<<54)+17;
    CloneLifecycle clock;assert(clock.reset(1)&&clock.advance(base));
    CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
    CloneCovariance p{};for(unsigned i=0;i<6;++i)p.p[i][i]=.02f;
    p.p[2][2]=initialYawVar;
    CloneAtomicScratch a{};CloneUpdateScratch w{};CloneCorrection result{};
    unsigned n=6,frame=0,due=0,seeded=0,accepted=0,skipped=0,invalidated=0;
    uint64_t revision=0;
    CloneTicket ticket{};CloneVisualSnapshot s{};float row[3][4]={};
    for(unsigned k=1;k<=6011;++k){
        const uint64_t now=base+uint64_t(k)*5000;
        assert(propagateCloneAtomic(m.current,p,n,clock,now-5000,now,
            {.0f,.0f,.33f},m.bias,1e-5f,1e-7f,a));
        if(k%20==0){
            assert(!due);frame=k/20;
            auto kind=clock.begin(1,frame,now,revision,1,ticket);
            assert(kind!=CloneBegin::reject);
            if(kind==CloneBegin::seed){
                clearInactive(p,6);n=6;
                assert(augmentClone(p,n));n=9;m.reference=m.current;
            }else{
                assert(n==9&&augmentClone(p,n));n=12;m.observation=m.current;
                s=snapshot(ticket,m.reference,m.observation);
                const double dt=double(ticket.stamp-ticket.refStamp)*1e-6;
                const double residual=wrap(yaw(m.observation)-yaw(m.reference)-.3*dt);
                // True relative camera rotation minus predicted (left tangent);
                // C maps IMU z to negative camera y. Whiten by sigma=.02rad.
                for(unsigned i=0;i<3;++i){
                    for(unsigned j=0;j<3;++j)row[i][j]=i==j?50.f:0.f;
                    row[i][3]=float(50*residual*s.linearization.c[i][2]);
                }
                CloneVisualRows h{};assert(cloneVisualRows(s.linearization,row,3,h));
                float rr[3][3],ro[3][3];rotation(m.reference,rr);rotation(m.observation,ro);
                for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
                    double v=0;for(unsigned z=0;z<3;++z)v+=h.h[i][z]*rr[j][z]+h.h[i][z+3]*ro[j][z];
                    assert(std::abs(v)<2e-4);
                }
            }
            due=k+(frame%17==0?11:2);
        }
        if(k==due){
            const auto t=clock.time();const auto rev=revision;
            if(!ticket.refSeq){
                assert(clock.finish(ticket,true,false,frame,revision,1)==CloneFinish::seed);
                ++seeded;
            }else{
                auto status=finishClonePairAtomic(m,p,n,clock,revision,1,s,ticket,
                    true,frame%11!=0,frame,row,3,30.f,.5f,1.f,w,result);
                if(frame%17==0){assert(status==CloneVisualCommit::invalidated&&n==6);++invalidated;}
                else if(frame%11==0){assert(status==CloneVisualCommit::skipped&&n==9);++skipped;}
                else {assert(status==CloneVisualCommit::accepted&&n==9);++accepted;}
                assert(revision==rev+(status==CloneVisualCommit::accepted?1:0));
            }
            assert(clock.time()==t);due=0;
        }
        checkP(p,n);
    }
    assert(!due&&n==9&&seeded==18&&accepted==240&&skipped==25&&invalidated==17);
    const double angle=wrap(yaw(m.current)-.3*6011*.005);
    assert(std::abs(angle)<.02&&std::abs(m.bias.z-.03f)<.001f);
    std::printf("steps=6011 seed=%u accepted=%u skip=%u invalid=%u yaw_error_rad=%.9g bias_error=%.9g\n",
        seeded,accepted,skipped,invalidated,angle,double(m.bias.z-.03f));
    return {angle,m.bias.z,p};
}
int main(){
    const auto a=run(.02f),b=run(.22f);
    assert(std::abs(a.angle-b.angle)<.002&&std::abs(a.bias-b.bias)<.0002);
    double err=0;
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j){
        const double expected=(i==2||i==8)&&(j==2||j==8)?.2:0;
        err=std::max(err,std::abs(double(b.p.p[i][j])-a.p.p[i][j]-expected));
    }
    assert(err<.005);
    std::printf("planar gauge covariance difference max error=%.9g\n",err);
}
