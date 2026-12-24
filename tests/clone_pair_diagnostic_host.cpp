#include "clone_visual_commit.hpp"
#include "clone_innovation_monitor.hpp"
#include "clone_innovation_axes.hpp"
#include "clone_innovation_lag.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
using namespace ase;
static bool equalQuat(Quat a,Quat b){
    return a.w==b.w&&a.x==b.x&&a.y==b.y&&a.z==b.z;
}
// Duplicate the prior only in the test. Production needs no P backup.
static CloneVisualCommit finishCompared(CloneVisualNominal& m,CloneCovariance& p,
    unsigned& n,CloneLifecycle& clock,uint64_t& revision,uint64_t cal,
    const CloneVisualSnapshot& snap,const CloneTicket& returned,bool captured,bool usable,
    uint64_t bankSeq,const float (&row)[3][4],unsigned rank,float gate,float maxAngle,
    float maxBiasDelta,CloneUpdateScratch& scratch,CloneCorrection& result,
    ClonePairInnovationDiagnostic& diagnostic){
    auto bm=m;auto bp=p;auto bn=n;auto bc=clock;auto br=revision;
    CloneUpdateScratch bs{};auto bo=result;
    const auto baseline=finishClonePairAtomic(bm,bp,bn,bc,br,cal,snap,returned,captured,usable,
        bankSeq,row,rank,gate,maxAngle,maxBiasDelta,bs,bo);
    const auto actual=finishClonePairAtomicWithDiagnostic(m,p,n,clock,revision,cal,snap,returned,
        captured,usable,bankSeq,row,rank,gate,maxAngle,maxBiasDelta,scratch,result,diagnostic);
    assert(actual==baseline&&n==bn&&revision==br);
    assert(clock.time()==bc.time()&&clock.referenceSeq()==bc.referenceSeq());
    assert(equalQuat(m.current,bm.current)&&equalQuat(m.reference,bm.reference)&&
        equalQuat(m.observation,bm.observation));
    assert(m.bias.x==bm.bias.x&&m.bias.y==bm.bias.y&&m.bias.z==bm.bias.z);
    assert(std::memcmp(p.p,bp.p,sizeof(p.p))==0);
    assert(std::memcmp(result.dx,bo.dx,sizeof(result.dx))==0);
    assert(std::memcmp(result.covariance.p,bo.covariance.p,sizeof(result.covariance.p))==0);
    assert(result.nis==bo.nis);
    return actual;
}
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
    ClonePairInnovationDiagnostic observed{};
    unsigned samples=0;
    CloneInnovationMonitor monitor;assert(monitor.reset(1,1,7,100000,0));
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
            assert(monitor.seed(ticket,7));assert(!monitor.seed(ticket,7));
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
        // Reuse the output across frames to verify automatic stale clearing.
        if(frame==12){
            auto stale=ticket;++stale.seq;
            assert(observed.innovation.rank!=0); // previous frame was valid
            assert(finishCompared(m,p,n,clock,revision,1,snap,stale,true,true,frame,row,rank,
                30.f,.5f,1.f,scratch,result,observed)==Status::unmatched);
            assert(observed.innovation.rank==0&&observed.ticket.seq==0&&n==12);
            assert(!monitor.complete(ticket,7,Status::unmatched,observed));
        }
        auto returned=ticket;if(frame==17)++returned.revision;
        const auto rev=revision;
        const auto status=finishCompared(m,p,n,clock,revision,1,snap,returned,true,frame!=5,frame,row,rank,
            frame==8?0.f:30.f,.5f,1.f,scratch,result,observed);
        assert(monitor.complete(ticket,7,status,observed));
        assert(!monitor.complete(ticket,7,status,observed));
        const bool expectSkip=frame==5||frame==8||frame==17||frame==19;
        if(frame==14){assert(status==Status::invalidated&&n==6);++invalidated;}
        else if(expectSkip){assert(status==Status::skipped&&n==9);++skipped;}
        else {assert(status==Status::accepted&&n==9);++accepted;}
        assert(revision==rev+(status==Status::accepted?1:0));
        const bool have=frame!=5&&frame!=14&&frame!=17&&frame!=19;
        assert(observed.innovation.rank==(have?rank:0));
        if(have)++samples;
        else {
            assert(observed.ticket.seq==0&&observed.ticket.stamp==0);
            for(const auto& r:observed.b)for(float v:r)assert(v==0);
        }
        InnovationAxes axes{};
        if(have){
            assert(cloneSameTicket(snap.ticket,returned)&&cloneSameTicket(observed.ticket,ticket));
            assert(observed.innovation.rank==rank);
            for(unsigned a=0;a<rank;++a){
                assert(observed.innovation.z[a]==row[a][3]);
                for(unsigned j=0;j<3;++j)assert(observed.b[a][j]==row[a][j]);
            }
            axes=cloneInnovationAxes(observed.b,observed.innovation.s,observed.innovation.z,rank);
            assert(axes.mask==(1u<<rank)-1);
            // Independent scalar reference for diagonal B, including row sign.
            for(unsigned a=0;a<rank;++a){
                const double expected=(b[a][a]>0?1.:-1.)*observed.innovation.z[a]/std::sqrt(double(observed.innovation.s[a][a]));
                assert(std::abs(double(axes.z[a])-expected)<2e-6);
            }
            if(frame==8)assert(observed.innovation.nis>0&&status==Status::skipped);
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
    assert(seeds==2&&accepted==13&&skipped==4&&invalidated==1&&samples==14);
    for(unsigned a=0;a<3;++a){
        assert(pre[a].count()==(a==0?9u:7u)&&post[a].count()==(a==0?7u:5u));
        assert(pre[a].count()==preBatch[a].n&&post[a].count()==postBatch[a].n);
        assert(monitor.count(a,false)==pre[a].count()&&monitor.count(a,true)==post[a].count());
        float r=0,s=0;assert(pre[a].rho(r)&&post[a].rho(s));
        assert(std::abs(r-preBatch[a].rho())<2e-5&&std::abs(s-postBatch[a].rho())<2e-5);
        float mr=0,ms=0;assert(monitor.rho(a,false,mr)&&monitor.rho(a,true,ms));assert(mr==r&&ms==s);
        std::printf("axis=%u pre_pairs=%u post_pairs=%u pre_rho=%.9g post_rho=%.9g\n",a,pre[a].count(),post[a].count(),r,s);
    }
    // Full-width identity, stale replay, shared-frame sequence, and window reset.
    CloneInnovationMonitor check;const uint64_t hi=uint64_t(1)<<32;
    assert(check.reset(hi+1,hi+2,hi+3,100,0));
    CloneTicket t={hi+1,hi+10,1000,0,0,0,hi+2};
    auto alias=t;alias.epoch=1;assert(!check.seed(alias,hi+3));
    alias=t;alias.cal=2;assert(!check.seed(alias,hi+3));
    assert(!check.seed(t,3));assert(check.seed(t,hi+3));
    ClonePairInnovationDiagnostic d{};d.innovation.rank=1;d.b[0][0]=50;d.innovation.s[0][0]=1;d.innovation.z[0]=1;
    for(unsigned i=1;i<=4;++i){
        t.refSeq=t.seq;t.refStamp=t.stamp;++t.seq;t.stamp+=100;d.ticket=t;
        if(i==3){t.refSeq-=1;d.ticket=t;} // same time, different shared frame
        assert(check.complete(t,hi+3,Status::accepted,d));
        assert(!check.complete(t,hi+3,Status::accepted,d));
    }
    assert(check.count(0,false)==2&&check.count(0,true)==2);
    assert(!check.reset(hi+1,hi+2,hi+3,100,100));assert(check.count(0,false)==2);
    assert(check.reset(hi+1,hi+2,hi+4,100,0));assert(check.count(0,false)==0);
    assert(!check.complete(t,hi+4,Status::accepted,d)); // reset must not admit replay
    t.refSeq=t.seq;t.refStamp=t.stamp;++t.seq;t.stamp+=100;d.ticket=t;d.ticket.cal=2;
    assert(check.complete(t,hi+4,Status::accepted,d)); // bad diagnostic is a missing sample
    t.refSeq=t.seq;t.refStamp=t.stamp;++t.seq;t.stamp+=100;d.ticket=t;
    assert(check.complete(t,hi+4,Status::accepted,d));assert(check.count(0,false)==0);
    assert(check.reset(hi+2,hi+2,hi+4,100,0));
    t={hi+2,1,100,0,0,0,hi+2};assert(check.seed(t,hi+4));
    std::printf("monitor_bytes=%zu\\n",sizeof(CloneInnovationMonitor));
    // An epoch/normalization change is explicit and clears the old window.
    pre[0].reset(2,300,100000,0);
    assert(pre[0].count()==0);
    assert(pre[0].push(1,100,base,base+100000,1)==clone_lag::Lag::Status::wrong_block);
    assert(pre[0].push(2,300,base,base+100000,1)==clone_lag::Lag::Status::seed);
    std::printf("frames=20 samples=%u accepted=%u skipped=%u invalidated=%u seeds=%u diagnostic_bytes=%zu\n",samples,accepted,skipped,invalidated,seeds,sizeof(ClonePairInnovationDiagnostic));
}
