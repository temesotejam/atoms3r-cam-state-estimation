#include "clone_visual_commit.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <cstring>
using namespace ase;
static bool same(Quat a,Quat b){return a.w==b.w&&a.x==b.x&&a.y==b.y&&a.z==b.z;}
static bool same(Vec3 a,Vec3 b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static bool same(const CloneCovariance& a,const CloneCovariance& b){return std::memcmp(&a,&b,sizeof a)==0;}
static double err(Quat q,const float* d,Quat v){
    const double t=std::hypot(std::hypot(double(d[0]),double(d[1])),double(d[2]));
    const double s=t?std::sin(t/2)/t:.5,c=std::cos(t/2),x=s*d[0],y=s*d[1],z=s*d[2];
    double a[]={q.w*c-q.x*x-q.y*y-q.z*z,q.w*x+q.x*c+q.y*z-q.z*y,
        q.w*y-q.x*z+q.y*c+q.z*x,q.w*z+q.x*y-q.y*x+q.z*c};
    double norm=0;for(double e:a)norm+=e*e;
    const double b[]={v.w,v.x,v.y,v.z};double e=0;
    for(unsigned i=0;i<4;++i)e=std::fmax(e,std::fabs(a[i]/std::sqrt(norm)-b[i]));
    return e;
}
static uint32_t rng=76001;
static float rnd(){rng=1664525u*rng+1013904223u;return float(rng>>8)/8388608.f-1.f;}
static Quat randomQ(){Quat q={rnd(),rnd(),rnd(),rnd()};assert(normalize(q));return q;}
int main(){
    unsigned cases=0,accepted=0,skipped=0,invalidated=0,unmatched=0,invariant=0;double maxErr=0;
    for(unsigned i=0;i<300;++i)for(unsigned mode=0;mode<17;++mode){
        CloneLifecycle clock;assert(clock.reset(1));assert(clock.advance(1000));
        uint64_t revision=mode==9?UINT64_MAX:7;CloneTicket seed{},ticket{};
        assert(clock.begin(1,1,1000,revision,4,seed)==CloneBegin::seed);
        assert(clock.finish(seed,true,false,1,revision,4)==CloneFinish::seed);
        assert(clock.advance(34000));assert(clock.begin(1,2,34000,revision,4,ticket)==CloneBegin::pair);
        assert(clock.advance(mode==6?85000:44000));
        CloneVisualNominal m={randomQ(),randomQ(),randomQ(),{.01f,-.02f,.03f}};
        // Relative D is synthesized below from q_obs^-1*q_ref and C=I.
        auto rmat=[](Quat q,float (&r)[3][3]){
            const float w=q.w,x=q.x,y=q.y,z=q.z;
            r[0][0]=1-2*(y*y+z*z);r[0][1]=2*(x*y-w*z);r[0][2]=2*(x*z+w*y);
            r[1][0]=2*(x*y+w*z);r[1][1]=1-2*(x*x+z*z);r[1][2]=2*(y*z-w*x);
            r[2][0]=2*(x*z-w*y);r[2][1]=2*(y*z+w*x);r[2][2]=1-2*(x*x+y*y);
        };
        CloneVisualSnapshot snap{};snap.ticket=ticket;
        float a[3][3],b[3][3];rmat(m.reference,a);rmat(m.observation,b);
        for(unsigned j=0;j<3;++j)for(unsigned k=0;k<3;++k){
            snap.linearization.c[j][k]=j==k?1.f:0.f;
            for(unsigned l=0;l<3;++l)snap.linearization.d[j][k]+=b[l][j]*a[l][k];
        }
        float factor[12][5];for(auto& v:factor)for(float& x:v)x=.1f*rnd();
        CloneCovariance p{};for(unsigned j=0;j<12;++j)for(unsigned k=0;k<=j;++k){
            float v=j==k?.02f:0.f;for(unsigned l=0;l<5;++l)v+=factor[j][l]*factor[k][l];
            p.p[j][k]=p.p[k][j]=v;
        }
        float row[3][4]={{1,0,0,.1f},{0,1,0,-.15f},{0,0,1,.2f}};
        const unsigned rank=1+i%3;CloneUpdateScratch w{};CloneCorrection c{},expected{};
        CloneVisualRows rows{};assert(cloneVisualRows(snap.linearization,row,rank,rows));
        assert(cloneJosephUpdate(p,rows.h,rows.z,rank,20,.5f,w,expected)==CloneUpdateStatus::accepted);
        const auto prior=m;const auto priorP=p;const auto time=clock.time();const auto oldRev=revision;
        if(mode==2)++ticket.seq;
        if(mode==3)++ticket.revision;
        if(mode==4)++revision;
        if(mode==8)row[0][3]=std::numeric_limits<float>::quiet_NaN();
        if(mode==10)++snap.ticket.stamp;
        unsigned n=mode==11?9:12;
        auto status=finishClonePairAtomic(m,p,n,clock,revision,mode==7?5:4,snap,ticket,
            mode!=5,true,mode==13?3:2,row,mode==15?0:rank,mode==1?0.f:20.f,
            mode==16?1e-12f:.5f,mode==12?1e-12f:1.f,w,c,50000,mode==14?1:50000);
        ++cases;assert(clock.time()==time);
        if(mode==2||mode==11){
            assert(status==(mode==2?CloneVisualCommit::unmatched:CloneVisualCommit::invariant));
            if(mode==2)++unmatched;else ++invariant;
            assert(same(m.current,prior.current)&&same(m.bias,prior.bias)&&same(m.reference,prior.reference)&&same(m.observation,prior.observation)&&same(p,priorP));
            assert(clock.referenceSeq()==1&&revision==oldRev);continue;
        }
        if(mode==5||mode==6||mode==7||mode==13){
            ++invalidated;assert(status==CloneVisualCommit::invalidated&&n==6&&clock.referenceSeq()==0);
            assert(same(m.current,prior.current)&&same(m.bias,prior.bias));
            for(unsigned j=0;j<12;++j)for(unsigned k=0;k<12;++k)assert(p.p[j][k]==(j<6&&k<6?priorP.p[j][k]:0.f));
            assert(revision==oldRev);
        }else{
            assert(n==9&&clock.referenceSeq()==2);
            const bool ok=mode==0;assert(status==(ok?CloneVisualCommit::accepted:CloneVisualCommit::skipped));
            const auto& src=ok?expected.covariance:priorP;
            for(unsigned j=0;j<12;++j)for(unsigned k=0;k<12;++k)
                assert(p.p[j][k]==(j<9&&k<9?src.p[j<6?j:j+3][k<6?k:k+3]:0.f));
            if(ok){++accepted;maxErr=std::fmax(maxErr,err(prior.current,expected.dx,m.current));
                maxErr=std::fmax(maxErr,err(prior.observation,expected.dx+9,m.reference));
                assert(same(m.bias,{prior.bias.x+expected.dx[3],prior.bias.y+expected.dx[4],prior.bias.z+expected.dx[5]}));
                assert(revision==oldRev+1);
            }else{++skipped;assert(same(m.current,prior.current)&&same(m.bias,prior.bias)&&same(m.reference,prior.observation));assert(revision==oldRev+(mode==4?1:0));}
        }
        const auto after=p;const auto afterM=m;const auto afterRev=revision;
        assert(finishClonePairAtomic(m,p,n,clock,revision,4,snap,ticket,true,true,2,row,rank,20,.5f,1.f,w,c)==CloneVisualCommit::unmatched);
        assert(same(p,after)&&same(m.current,afterM.current)&&same(m.reference,afterM.reference)&&same(m.bias,afterM.bias)&&revision==afterRev);
    }
    for(unsigned i=0;i<300;++i){
        const Quat q=randomQ();float d[3]={rnd(),rnd(),rnd()};
        const float norm=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);
        for(float& x:d)x*=.499f/norm;
        Quat v{};assert(cloneVisualInject(q,d,v));maxErr=std::fmax(maxErr,err(q,d,v));
    }
    assert(maxErr<3e-7);
    std::printf("cases=%u accepted=%u skipped=%u invalidated=%u unmatched=%u invariant=%u max_q_component_error=%.9g snapshot=%zu nominal=%zu clock=%zu scratch=%zu result=%zu\n",cases,accepted,skipped,invalidated,unmatched,invariant,maxErr,sizeof(CloneVisualSnapshot),sizeof(CloneVisualNominal),sizeof(CloneLifecycle),sizeof(CloneUpdateScratch),sizeof(CloneCorrection));
}
