#include "clone_joseph_update.hpp"
#include "clone_innovation_axes.hpp"
#include "clone_innovation_lag.hpp"
#include "clone_visual_jacobian.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
// Test seam only: the original atomic commit retains its lifecycle and injection.
namespace ase {
static CloneInnovationSnapshot observed{};
static unsigned calls=0;
static CloneUpdateStatus observeJoseph(const CloneCovariance& p,const float (&h)[3][6],
    const float (&z)[3],unsigned r,float gate,float maxAngle,CloneUpdateScratch& w,CloneCorrection& out){
    ++calls;
    CloneUpdateScratch baselineScratch{};
    CloneCorrection baseline{};
    const auto expected=cloneJosephUpdate(p,h,z,r,gate,maxAngle,baselineScratch,baseline);
    const auto actual=cloneJosephUpdateWithDiagnostic(p,h,z,r,gate,maxAngle,w,out,&observed);
    assert(actual==expected);
    if(actual==CloneUpdateStatus::accepted){
        assert(std::memcmp(out.dx,baseline.dx,sizeof(out.dx))==0);
        assert(std::memcmp(out.covariance.p,baseline.covariance.p,sizeof(out.covariance.p))==0);
        assert(out.nis==baseline.nis);
    }
    return actual;
}
}
#define cloneJosephUpdate observeJoseph
#include "clone_visual_commit.hpp"
#undef cloneJosephUpdate
using namespace ase;

struct Batch {
    double x[20]{},y[20]{};
    unsigned n=0;
    bool valid=false;
    float prev=0;
    uint64_t stamp=0;
    void feed(uint64_t ref,uint64_t obs,bool ok,float v){
        if(ok&&valid&&stamp==ref){assert(n<20);x[n]=prev;y[n]=v;++n;}
        valid=ok;prev=v;stamp=obs;
    }
    double rho() const {
        assert(n>1);
        double mx=0,my=0,xx=0,yy=0,xy=0;
        for(unsigned i=0;i<n;++i){mx+=x[i];my+=y[i];}
        mx/=n;my/=n;
        for(unsigned i=0;i<n;++i){const double a=x[i]-mx,b=y[i]-my;xx+=a*a;yy+=b*b;xy+=a*b;}
        return xy/std::sqrt(xx*yy);
    }
};
int main(){
    using Status=CloneVisualCommit;
    constexpr uint64_t base=(uint64_t(1)<<54)+17;
    CloneLifecycle clock;assert(clock.reset(1)&&clock.advance(base));
    CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
    CloneCovariance p{};for(unsigned i=0;i<6;++i)p.p[i][i]=.02f;
    CloneUpdateScratch scratch{};CloneCorrection result{};
    unsigned n=6,seeds=0,accepted=0,skipped=0,invalidated=0;
    uint64_t revision=0;
    clone_lag::Lag pre[3],post[3];Batch preBatch[3],postBatch[3];
    for(unsigned a=0;a<3;++a){pre[a].reset(1,100+a,100000,0);post[a].reset(1,200+a,100000,0);}
    const float missing=std::numeric_limits<float>::quiet_NaN();
    for(unsigned frame=1;frame<=20;++frame){
        const uint64_t stamp=base+uint64_t(frame)*100000;
        assert(clock.advance(stamp));
        CloneTicket ticket{};
        const auto kind=clock.begin(1,frame,stamp,revision,1,ticket);
        assert(kind!=CloneBegin::reject);
        // Add a synthetic independent attitude covariance increment. This is
        // a wiring fixture, not a physical IMU trajectory or calibrated model.
        for(unsigned a=0;a<3;++a)p.p[a][a]+=.0001f;
        if(kind==CloneBegin::seed){
            assert(frame==1||frame==15);
            clearInactive(p,6);n=6;assert(augmentClone(p,n));n=9;m.reference=m.current;
            assert(clock.advance(stamp+10000));
            assert(clock.finish(ticket,true,false,frame,revision,1)==CloneFinish::seed);
            ++seeds;
            for(unsigned a=0;a<3;++a){
                pre[a].breakChain();post[a].breakChain();
                preBatch[a].valid=false;postBatch[a].valid=false;
            }
            continue;
        }
        assert(n==9&&augmentClone(p,n));n=12;m.observation=m.current;
        CloneVisualSnapshot snap{};snap.ticket=ticket;
        for(unsigned i=0;i<3;++i)snap.linearization.d[i][i]=snap.linearization.c[i][i]=1;
        const unsigned rank=frame==10?1:3;
        float row[3][4]{},b[3][3]{};
        // Alternate row signs; recovered axes retain their physical sign.
        for(unsigned a=0;a<rank;++a){
            const float sign=frame%2?1.f:-1.f;
            row[a][a]=b[a][a]=50.f*sign;
            row[a][3]=sign*(.1f*float(int((frame*(a+2))%7)-3)+.03f);
        }
        if(frame==19)row[0][3]=missing;
        assert(clock.advance(stamp+(frame==14?55000:10000)));
        observed={};
        if(frame==12){
            auto stale=ticket;++stale.seq;
            const unsigned before=calls;
            assert(finishClonePairAtomic(m,p,n,clock,revision,1,snap,stale,true,true,frame,row,rank,
                30.f,.5f,1.f,scratch,result)==Status::unmatched);
            assert(calls==before&&observed.rank==0&&n==12);
        }
        auto returned=ticket;if(frame==17)++returned.revision;
        const auto rev=revision;
        const unsigned before=calls;
        const auto status=finishClonePairAtomic(m,p,n,clock,revision,1,snap,returned,true,frame!=5,frame,row,rank,
            frame==8?0.f:30.f,.5f,1.f,scratch,result);
        const bool expectSkip=frame==5||frame==8||frame==17||frame==19;
        if(frame==14){assert(status==Status::invalidated&&n==6);++invalidated;}
        else if(expectSkip){assert(status==Status::skipped&&n==9);++skipped;}
        else {assert(status==Status::accepted&&n==9);++accepted;}
        assert(revision==rev+(status==Status::accepted?1:0));
        const bool have=frame!=5&&frame!=14&&frame!=17&&frame!=19;
        assert(calls==before+(have?1:0));
        assert(observed.rank==(have?rank:0));
        InnovationAxes axes{};
        if(have){
            assert(cloneSameTicket(snap.ticket,returned));
            assert(observed.rank==rank);
            for(unsigned a=0;a<rank;++a)assert(observed.z[a]==row[a][3]);
            axes=cloneInnovationAxes(b,observed.s,observed.z,rank);
            assert(axes.mask==(1u<<rank)-1);
            // Independent scalar reference for diagonal B, including row sign.
            for(unsigned a=0;a<rank;++a){
                const double expected=(b[a][a]>0?1.:-1.)*observed.z[a]/std::sqrt(double(observed.s[a][a]));
                assert(std::abs(double(axes.z[a])-expected)<2e-6);
            }
            if(frame==8)assert(observed.nis>0&&status==Status::skipped);
        }
        for(unsigned a=0;a<3;++a){
            const bool valid=(axes.mask&(1u<<a))!=0;
            const bool used=valid&&status==Status::accepted;
            // A matched but unavailable observation advances the watermark
            // via invalid input; never reuse the previous snapshot.
            pre[a].push(1,100+a,ticket.refStamp,ticket.stamp,valid?axes.z[a]:missing);
            post[a].push(1,200+a,ticket.refStamp,ticket.stamp,used?axes.z[a]:missing);
            preBatch[a].feed(ticket.refStamp,ticket.stamp,valid,axes.z[a]);
            postBatch[a].feed(ticket.refStamp,ticket.stamp,used,axes.z[a]);
        }
    }
    assert(seeds==2&&accepted==13&&skipped==4&&invalidated==1&&calls==14);
    for(unsigned a=0;a<3;++a){
        assert(pre[a].count()==(a==0?9u:7u)&&post[a].count()==(a==0?7u:5u));
        assert(pre[a].count()==preBatch[a].n&&post[a].count()==postBatch[a].n);
        float r=0,s=0;assert(pre[a].rho(r)&&post[a].rho(s));
        assert(std::abs(r-preBatch[a].rho())<2e-5&&std::abs(s-postBatch[a].rho())<2e-5);
        std::printf("axis=%u pre_pairs=%u post_pairs=%u pre_rho=%.9g post_rho=%.9g\n",a,pre[a].count(),post[a].count(),r,s);
    }
    // An epoch/normalization change is explicit and clears the old window.
    pre[0].reset(2,300,100000,0);
    assert(pre[0].count()==0);
    assert(pre[0].push(1,100,base,base+100000,1)==clone_lag::Lag::Status::wrong_block);
    assert(pre[0].push(2,300,base,base+100000,1)==clone_lag::Lag::Status::seed);
    std::printf("frames=20 calls=%u accepted=%u skipped=%u invalidated=%u seeds=%u\n",calls,accepted,skipped,invalidated,seeds);
}
