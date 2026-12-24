#include "clone_atomic_propagation.hpp"
#include "clone_joseph_update.hpp"
#include "clone_visual_jacobian.hpp"
#include "clone_gauge_projection.hpp"
#include <cstring>
// Test-only seam: include the real atomic visual commit with its Joseph call
// redirected in this single translation unit. All its clock, gate, injection,
// reset and promotion logic remains unchanged. Never include in firmware.
namespace ase {
static const float (*testN)[3]=nullptr;
static bool testProject=false,testFault=false;
static float testH[3][6]={};
static double testPostPeak=0,testChangePeak=0;
static unsigned testCalls=0,testRejects=0;
static CloneUpdateStatus testJoseph(const CloneCovariance& p,const float (&h)[3][6],
    const float (&z)[3],unsigned r,float gate,float maxAngle,CloneUpdateScratch& w,CloneCorrection& out){
    ++testCalls;
    float n[6][3]={},candidate[3][6]={};
    std::memcpy(candidate,h,sizeof(candidate));
    if(!testFault)for(unsigned i=0;i<6;++i)for(unsigned j=0;j<3;++j)n[i][j]=testN[i][j];
    if(testProject&&!projectCloneGauge(candidate,r,n)){++testRejects;return CloneUpdateStatus::invalid;}
    double change=0,norm=0,leak=0;
    for(unsigned i=0;i<r;++i){
        for(unsigned j=0;j<6;++j){
            const double d=double(candidate[i][j])-h[i][j];
            change+=d*d;norm+=double(h[i][j])*h[i][j];
        }
        for(unsigned j=0;j<3;++j){
            double v=0;for(unsigned k=0;k<6;++k)v+=double(candidate[i][k])*n[k][j];
            leak+=v*v;
        }
    }
    const double rel=norm>0?std::sqrt(change/norm):0;
    // Experimental bound only; not a calibrated image-quality threshold.
    if(testProject&&rel>0.01){++testRejects;return CloneUpdateStatus::invalid;}
    if(rel>testChangePeak)testChangePeak=rel;
    const double post=std::sqrt(leak)/50;
    if(post>testPostPeak)testPostPeak=post;
    std::memcpy(testH,candidate,sizeof(testH));
    return cloneJosephUpdate(p,candidate,z,r,gate,maxAngle,w,out);
}
}
#define cloneJosephUpdate testJoseph
#include "clone_visual_commit.hpp"
#undef cloneJosephUpdate
#include <cassert>
#include <cstdio>
#include <algorithm>
using namespace ase;
// Test-only owner. Deliberately does not implement worker synchronization.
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

// 3D extension of the planar regression. Synthetic full-rank rotations, no images.
// Audit actual F, K and reset in a baseline and experimental test seam.
struct DQuat { double w,x,y,z; };
static DQuat mul(DQuat a,DQuat b){
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
        a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
        a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
        a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
static DQuat step(DQuat q,double x,double y,double z){
    const double t=std::sqrt(x*x+y*y+z*z),s=t>0?std::sin(t/2)/t:.5;
    return mul(q,{std::cos(t/2),s*x,s*y,s*z});
}
static Quat narrow(DQuat q){return {float(q.w),float(q.x),float(q.y),float(q.z)};}
static double angleError(Quat q,DQuat truth){
    const auto e=mul({truth.w,-truth.x,-truth.y,-truth.z},{q.w,q.x,q.y,q.z});
    return 2*std::atan2(std::sqrt(e.x*e.x+e.y*e.y+e.z*e.z),std::abs(e.w));
}
static void residual(const CloneVisualSnapshot& pred,const CloneVisualSnapshot& truth,float (&row)[3][4]){
    double e[3][3]={};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        for(unsigned k=0;k<3;++k)e[i][j]+=double(truth.linearization.d[i][k])*pred.linearization.d[j][k];
    const double v[3]={.5*(e[2][1]-e[1][2]),.5*(e[0][2]-e[2][0]),.5*(e[1][0]-e[0][1])};
    const double s=std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
    const double c=.5*(e[0][0]+e[1][1]+e[2][2]-1), f=s>1e-10?std::atan2(s,c)/s:1;
    for(unsigned i=0;i<3;++i){for(unsigned j=0;j<3;++j)row[i][j]=i==j?50.f:0.f;row[i][3]=float(50*f*v[i]);}
}
static void propagateGauge(float (&g)[12][3],const CloneTransition& f){
    float tmp[3][3]={};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        for(unsigned k=0;k<6;++k)tmp[i][j]+=f.g[i][k]*g[k][j];
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)g[i][j]=tmp[i][j];
}
static void copyGauge(float (&g)[12][3],unsigned to,unsigned from){
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)g[to+i][j]=g[from+i][j];
}
static void updateGauge(float (&g)[12][3],const CloneVisualRows& h,const CloneUpdateScratch& w,const CloneCorrection& result){
    float hg[3][3]={};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        for(unsigned k=0;k<6;++k)hg[i][j]+=h.h[i][k]*g[k+6][j];
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<3;++j)
        for(unsigned k=0;k<3;++k)g[i][j]-=w.k[i][k]*hg[k][j];
    for(unsigned o=0;o<12;o+=3)if(o!=3){
        float jr[3][3];clone_detail::rightJacobian(result.dx+o,jr);float tmp[3][3]={};
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
            for(unsigned k=0;k<3;++k)tmp[i][j]+=jr[i][k]*g[o+k][j];
        for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)g[o+i][j]=tmp[i][j];
    }
}
struct Metrics { double angle,bias,pre,post,change; };
static Metrics run(bool projected,bool fault){
    testProject=projected;testFault=false;testCalls=testRejects=0;
    testPostPeak=testChangePeak=0;
    // Use same delayed frame schedule as 078, with nonidentity camera extrinsic.
    constexpr uint64_t base=(uint64_t(1)<<54)+17;
    CloneLifecycle clock;assert(clock.reset(1)&&clock.advance(base));
    CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
    DQuat truth={1,0,0,0},refTruth=truth,obsTruth=truth;
    CloneCovariance p{};for(unsigned i=0;i<6;++i)p.p[i][i]=.02f;
    CloneAtomicScratch a{};CloneUpdateScratch w{};CloneCorrection result{};
    float g[12][3]={};for(unsigned i=0;i<3;++i)g[i][i]=1;
    testN=g+6;
    double freshPeak=0,transportPeak=0;
    unsigned n=6,frame=0,due=0,seeded=0,accepted=0,skipped=0,invalidated=0;
    uint64_t revision=0;CloneTicket ticket{};CloneVisualSnapshot s{};float row[3][4]={};
    for(unsigned k=1;k<=2011;++k){
        const double t=k*.005,x=.43*std::sin(.8*t)+.15,y=.34*std::cos(1.1*t)-.09,z=.31+.21*std::sin(.53*t);
        truth=step(truth,x*.005,y*.005,z*.005);
        const uint64_t now=base+uint64_t(k)*5000;
        assert(propagateCloneAtomic(m.current,p,n,clock,now-5000,now,
            {float(x+.031),float(y-.022),float(z+.017)},m.bias,1e-5f,1e-7f,a));
        propagateGauge(g,a.f);
        if(k%20==0){
            assert(!due);frame=k/20;
            const auto kind=clock.begin(1,frame,now,revision,1,ticket);
            assert(kind!=CloneBegin::reject);
            if(kind==CloneBegin::seed){
                clearInactive(p,6);n=6;assert(augmentClone(p,n));n=9;m.reference=m.current;refTruth=truth;
                copyGauge(g,6,0);
            }else{
                assert(n==9&&augmentClone(p,n));n=12;m.observation=m.current;obsTruth=truth;
                copyGauge(g,9,0);s=snapshot(ticket,m.reference,m.observation);
                residual(s,snapshot(ticket,narrow(refTruth),narrow(obsTruth)),row);
            }
            due=k+(frame%17==0?11:2);
        }
        if(k==due){
            const auto stamp=clock.time(),rev=revision;
            if(!ticket.refSeq){assert(clock.finish(ticket,true,false,frame,revision,1)==CloneFinish::seed);++seeded;}
            else {
                CloneVisualRows h{};assert(cloneVisualRows(s.linearization,row,3,h));
                if(frame%17!=0&&frame%11!=0){
                    float rr[3][3],ro[3][3];rotation(m.reference,rr);rotation(m.observation,ro);
                    double f2=0,t2=0;
                    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
                        double vf=0,vt=0;
                        for(unsigned l=0;l<3;++l){
                            vf+=double(h.h[i][l])*rr[j][l]+double(h.h[i][l+3])*ro[j][l];
                            vt+=double(h.h[i][l])*g[l+6][j]+double(h.h[i][l+3])*g[l+9][j];
                        }
                        f2+=vf*vf;t2+=vt*vt;
                    }
                    freshPeak=std::max(freshPeak,std::sqrt(f2)/50);
                    transportPeak=std::max(transportPeak,std::sqrt(t2)/50);
                }
                const bool injected=fault&&frame==13;
                testFault=injected;
                CloneCovariance expectedP=p;
                const CloneVisualNominal before=m;
                if(injected)promoteObservation(expectedP);
                const auto status=finishClonePairAtomic(m,p,n,clock,revision,1,s,ticket,true,frame%11!=0,frame,row,3,30.f,.5f,1.f,w,result);
                if(frame%17==0){assert(status==CloneVisualCommit::invalidated&&n==6);++invalidated;
                    for(unsigned i=6;i<12;++i)for(float& v:g[i])v=0;}
                else{
                    if(frame%11==0||injected){
                        assert(status==CloneVisualCommit::skipped&&n==9);++skipped;
                        if(injected){
                            assert(std::memcmp(&p,&expectedP,sizeof(p))==0);
                            assert(std::memcmp(&m.current,&before.current,sizeof(Quat))==0);
                            assert(std::memcmp(&m.bias,&before.bias,sizeof(Vec3))==0);
                            assert(std::memcmp(&m.reference,&before.observation,sizeof(Quat))==0);
                        }
                    }else{
                        assert(status==CloneVisualCommit::accepted&&n==9);++accepted;
                        // Transport through the ACTUAL H used by Joseph, then reset.
                        std::memcpy(h.h,testH,sizeof(testH));updateGauge(g,h,w,result);
                    }
                    copyGauge(g,6,9);for(unsigned i=9;i<12;++i)for(float& v:g[i])v=0;refTruth=obsTruth;
                }
                assert(revision==rev+(status==CloneVisualCommit::accepted?1:0));
            }
            assert(clock.time()==stamp);due=0;
        }
        checkP(p,n);
    }
    assert(!due&&n==9&&seeded==6&&accepted==(fault?79u:80u)&&skipped==(fault?10u:9u)&&invalidated==5);
    assert(testCalls==80&&testRejects==(fault?1u:0u));
    const double angle=angleError(m.current,truth),dx=m.bias.x-.031,dy=m.bias.y+.022,dz=m.bias.z-.017;
    const double bias=std::sqrt(dx*dx+dy*dy+dz*dz);
    std::printf("gauge projected=%d fault=%d steps=2011 seed=%u accepted=%u skip=%u invalid=%u calls=%u rejects=%u angle_rad=%.9g bias_rad_s=%.9g fresh_HN=%.9g pre_HN=%.9g post_HN=%.9g relative_change=%.9g\n",
        projected,fault,seeded,accepted,skipped,invalidated,testCalls,testRejects,angle,bias,freshPeak,transportPeak,testPostPeak,testChangePeak);
    assert(angle<.03&&bias<.004&&freshPeak<1e-5&&transportPeak>1e-5);
    if(projected)assert(testPostPeak<3e-6&&testChangePeak<.01);
    else assert(testPostPeak>1e-5&&testChangePeak==0);
    testN=nullptr;
    return {angle,bias,transportPeak,testPostPeak,testChangePeak};
}
int main(){
    const auto base=run(false,false),projected=run(true,false),fault=run(true,true);
    assert(projected.post<base.post*.1);
    assert(std::abs(projected.angle-base.angle)<.002&&std::abs(projected.bias-base.bias)<.001);
    assert(fault.post<3e-6);
}
