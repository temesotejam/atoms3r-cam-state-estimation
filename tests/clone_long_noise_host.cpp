#include "clone_atomic_propagation.hpp"
#include "clone_visual_commit.hpp"
#include <cassert>
#include <cstdio>
#include <algorithm>
#include <initializer_list>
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
// Audit the actual baseline F, K and reset, without changing the production update.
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

 // 138: identical synthetic gyro streams for all modes; no gravity/magnetic aiding.
 // Separate RNG streams for bias/gyro and vision. Approximate N(0,1) via 12 uniforms.
 struct Rng {
     uint32_t s;
     double normal() {
         double z=-6;
         for(int i=0;i<12;++i){
             s^=s<<13;s^=s>>17;s^=s<<5;
             z+=(double(s)+.5)/4294967296.;
         }
         return z;
     }
 };
 // 139: final bias marginal NEES (3D; no attitude gauge inversion).
 static double biasNees(const CloneCovariance& p,const double (&e)[3]){
     double l[3][3]={},y[3]={};
     for(unsigned i=0;i<3;++i){
         for(unsigned j=0;j<=i;++j){
             double x=p.p[3+i][3+j];
             for(unsigned k=0;k<j;++k)x-=l[i][k]*l[j][k];
             if(i==j){assert(x>0&&std::isfinite(x));l[i][j]=std::sqrt(x);}
             else l[i][j]=x/l[j][j];
         }
         double x=e[i];for(unsigned j=0;j<i;++j)x-=l[i][j]*y[j];
         y[i]=x/l[i][i];
     }
     const double v=y[0]*y[0]+y[1]*y[1]+y[2]*y[2];
     assert(std::isfinite(v));return v;
 }
 // 140: actual fixed-bias Tilt plus a test-only adaptive PI baseline.
 // Both receive the same gravity/gyro observations, with identical start state.
 struct GravityPI {
     Quat q={1,0,0,0};
     Vec3 bias={0,0,0};
     unsigned corrections=0;
     void update(Vec3 g,Vec3 acc,float dt){
         const float w[3]={g.x-bias.x,g.y-bias.y,g.z-bias.z};
         assert(cloneNominalCandidate(q,w,dt,q));
         const float n2=acc.x*acc.x+acc.y*acc.y+acc.z*acc.z;
         if(n2<.81f||n2>1.21f)return;
         const float s=1/std::sqrt(n2);
         const Vec3 h={2*(q.x*q.z-q.w*q.y),2*(q.y*q.z+q.w*q.x),
             1-2*(q.x*q.x+q.y*q.y)};
         const Vec3 e={s*(acc.y*h.z-acc.z*h.y),s*(acc.z*h.x-acc.x*h.z),
             s*(acc.x*h.y-acc.y*h.x)};
         const float corr[3]={1.5f*e.x,1.5f*e.y,1.5f*e.z};
         assert(cloneNominalCandidate(q,corr,dt,q));
         bias.x-=.08f*dt*e.x;bias.y-=.08f*dt*e.y;bias.z-=.08f*dt*e.z;
         const float bn=std::sqrt(bias.x*bias.x+bias.y*bias.y+bias.z*bias.z);
         if(bn>.2f){bias.x*=.2f/bn;bias.y*=.2f/bn;bias.z*=.2f/bn;}
         ++corrections;
     }
 };
 struct GravityStats {
     double sum=0,final=0,stress=0,after=0,maxAngle=0;
     unsigned accept=0;
     void add(Quat q,DQuat truth,unsigned k){
         const double e=angleError(q,truth);
         assert(std::isfinite(e));
         sum+=e*e;maxAngle=std::max(maxAngle,e);
         if(k>4000&&k<=6000)stress+=e*e;
         if(k>6000)after+=e*e;
         if(k==12000)final=e*e;
     }
 };
 struct Stats {
     double sum=0,final=0,bias=0,gyro=0,gyroFinal=0,maxAngle=0,biasNeesSum=0,biasTrace=0;
     unsigned seed=0,accept=0,skip=0,invalid=0;
     GravityStats gravity[4];
 };
 static Stats run(unsigned seed,unsigned hz,bool shared=false){
     constexpr uint64_t base=(uint64_t(1)<<54)+17;
     constexpr unsigned steps=12000,delay=2;
     constexpr double dt=.005,sg=.015,sb=.00031622776601683794,sv=.004363323129985824;
     Rng imu{seed},vision{seed^0x9e3779b9u},accNoise{seed^0x85ebca6bu};
     double b[3];for(auto& x:b)x=.012*imu.normal();
     CloneLifecycle clock;assert(clock.reset(1)&&clock.advance(base));
     CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
     Quat raw=m.current;
     DQuat truth={1,0,0,0},refTruth=truth,obsTruth=truth;
     DQuat refNoisy=truth,obsNoisy=truth;
     CloneCovariance p{};
     for(unsigned i=0;i<3;++i)p.p[i+3][i+3]=.012f*.012f;
     CloneAtomicScratch a{};CloneUpdateScratch w{};CloneCorrection result{};
     unsigned n=6,due=0,frame=0;uint64_t revision=0;
     CloneTicket ticket{};CloneVisualSnapshot s{};float row[3][4]={};
     Stats out;
     Tilt tilt[2];GravityPI pi[2];
     for(auto& x:tilt){
         assert(x.reset({1,0,0,0},{0,0,0}));
         assert(x.gyro(base,{0,0,0}));
         assert(!x.accel(base,{0,0,1})); // establish accel time
     }
     for(unsigned k=1;k<=steps+delay;++k){
         const double t=k*dt;
         const double rate[3]={.43*std::sin(.8*t)+.15,.34*std::cos(1.1*t)-.09,.31+.21*std::sin(.53*t)};
         double g[3];
         for(unsigned j=0;j<3;++j){
             b[j]+=sb*std::sqrt(dt)*imu.normal();
             g[j]=rate[j]+b[j]+sg*imu.normal();
         }
         truth=step(truth,rate[0]*dt,rate[1]*dt,rate[2]*dt);
         const uint64_t now=base+uint64_t(k)*5000;
         const float gf[3]={float(g[0]),float(g[1]),float(g[2])};
         assert(cloneNominalCandidate(raw,gf,float(now-(now-5000))*1e-6f,raw));
         assert(propagateCloneAtomic(m.current,p,n,clock,now-5000,now,
             {gf[0],gf[1],gf[2]},m.bias,float(sg*sg*dt),float(sb*sb),a));
         if(k<=steps&&k%(200/hz)==0){
             assert(!due);++frame;
             if(shared){
                 // One noisy orientation per frame; reuse exactly the same
                 // frame in the next pair. Match pair marginal to first order.
                 double v[3];for(auto& x:v)x=sv/std::sqrt(2.)*vision.normal();
                 obsNoisy=step(truth,v[0],v[1],v[2]);
             }
             const auto kind=clock.begin(1,frame,now,revision,1,ticket);
             assert(kind!=CloneBegin::reject);
             if(kind==CloneBegin::seed){
                 clearInactive(p,6);n=6;assert(augmentClone(p,n));n=9;
                 m.reference=m.current;refTruth=truth;
                 if(shared)refNoisy=obsNoisy;
             }else{
                 assert(n==9&&augmentClone(p,n));n=12;m.observation=m.current;obsTruth=truth;
                 s=snapshot(ticket,m.reference,m.observation);
                 if(shared){
                     residual(s,snapshot(ticket,narrow(refNoisy),narrow(obsNoisy)),row);
                 }else{
                     double v[3];for(auto& x:v)x=sv*vision.normal();
                     // Independent pair rotation error, expressed through body->camera.
                     const auto noisy=step(obsTruth,v[0],v[1],v[2]);
                     residual(s,snapshot(ticket,narrow(refTruth),narrow(noisy)),row);
                 }
                 for(auto& rr:row)for(float& x:rr)x*=float(1/(50*sv));
             }
             due=k+delay;
         }
         if(k==due){
             if(!ticket.refSeq){
                 assert(clock.finish(ticket,true,false,frame,revision,1)==CloneFinish::seed);
                 ++out.seed;
             }else{
                 const auto status=finishClonePairAtomic(m,p,n,clock,revision,1,s,ticket,true,true,frame,row,3,30.f,.5f,1.f,w,result);
                 if(status==CloneVisualCommit::accepted)++out.accept;
                 else if(status==CloneVisualCommit::skipped)++out.skip;
                 else if(status==CloneVisualCommit::invalidated)++out.invalid;
                 else assert(false);
                 assert(n==9);refTruth=obsTruth;
                 if(shared)refNoisy=obsNoisy;
             }
             due=0;
         }
         if(k%20==0||k==steps+delay)checkP(p,n);
         if(k<=steps){
             // R(q)^T times world +Z; 0.25g world +X stress for 20<t<=30.
             // Noise stream is independent of the original gyro and vision RNG.
             const double x=truth.x,y=truth.y,z=truth.z,w=truth.w;
             const double gx=2*(x*z-w*y),gy=2*(y*z+w*x),gz=1-2*(x*x+y*y);
             const double nx=.015*accNoise.normal(),ny=.015*accNoise.normal(),nz=.015*accNoise.normal();
             const Vec3 gyro={gf[0],gf[1],gf[2]};
             for(unsigned j=0;j<2;++j){
                 const double h=j&&k>4000&&k<=6000?.25:0;
                 const Vec3 ac={float(gx+nx+h*(1-2*(y*y+z*z))),
                     float(gy+ny+h*2*(x*y-w*z)),float(gz+nz+h*2*(x*z+w*y))};
                 assert(tilt[j].gyro(now,gyro));
                 out.gravity[j].accept+=tilt[j].accel(now,ac);
                 assert(tilt[j].fresh(now));
                 pi[j].update(gyro,ac,float(dt));
                 out.gravity[j].add(tilt[j].q(),truth,k);
                 out.gravity[2+j].add(pi[j].q,truth,k);
             }
             const double e=angleError(m.current,truth),er=angleError(raw,truth);
             assert(std::isfinite(e)&&std::isfinite(er));
             out.sum+=e*e;out.gyro+=er*er;out.maxAngle=std::max(out.maxAngle,e);
             if(k==steps){
                 out.final=e*e;out.gyroFinal=er*er;
                 const double bx=m.bias.x-b[0],by=m.bias.y-b[1],bz=m.bias.z-b[2];
                 out.bias=bx*bx+by*by+bz*bz;
                 const double be[3]={bx,by,bz};
                 out.biasNeesSum=biasNees(p,be);
                 for(unsigned j=3;j<6;++j)out.biasTrace+=p.p[j][j];
             }
         }
     }
     for(unsigned j=0;j<2;++j){
         assert(out.gravity[j].accept==tilt[j].corrections());
         out.gravity[2+j].accept=pi[j].corrections;
     }
     assert(!due&&out.seed+out.accept+out.skip+out.invalid==60*hz);
     assert(out.invalid==0&&revision==out.accept);
     if(hz==5){assert(out.seed==300&&out.accept==0&&out.skip==0);assert(std::abs(out.sum-out.gyro)<1e-5);}
     else {assert(out.seed==1&&out.accept+out.skip==60*hz-1);}
     return out;
 }
 int main(){
     constexpr unsigned seeds=8,steps=12000;
     double rawReference=-1;GravityStats gravityReference[4];
     for(bool shared:{false,true})for(unsigned hz:{5u,10u,20u}){
         if(shared&&hz==5)continue; // 5Hz has no pair under current lifecycle.
         Stats all;
         for(unsigned seed=1;seed<=seeds;++seed){
             const auto x=run(seed,hz,shared);
             all.sum+=x.sum;all.final+=x.final;all.bias+=x.bias;
             all.gyro+=x.gyro;all.gyroFinal+=x.gyroFinal;
             all.biasNeesSum+=x.biasNeesSum;all.biasTrace+=x.biasTrace;
             all.maxAngle=std::max(all.maxAngle,x.maxAngle);
             all.seed+=x.seed;all.accept+=x.accept;all.skip+=x.skip;all.invalid+=x.invalid;
             for(unsigned j=0;j<4;++j){
                 auto& dst=all.gravity[j];const auto& src=x.gravity[j];
                 dst.sum+=src.sum;dst.final+=src.final;dst.stress+=src.stress;dst.after+=src.after;
                 dst.maxAngle=std::max(dst.maxAngle,src.maxAngle);dst.accept+=src.accept;
             }
         }
         constexpr double deg=57.29577951308232;
         if(rawReference<0){
             rawReference=all.gyro;
             for(unsigned j=0;j<4;++j){
                 gravityReference[j]=all.gravity[j];const auto& g=all.gravity[j];
                 std::printf("gravity mode=%s accel=%s rmse_deg=%.8g final_deg=%.8g stress_window_deg=%.8g after_window_deg=%.8g max_deg=%.8g accepted=%u\n",
                     j<2?"fixed_tilt":"adaptive_pi",j%2?"horizontal_025g":"clean",
                     deg*std::sqrt(g.sum/(seeds*steps)),deg*std::sqrt(g.final/seeds),
                     deg*std::sqrt(g.stress/(seeds*2000)),deg*std::sqrt(g.after/(seeds*6000)),
                     deg*g.maxAngle,g.accept);
             }
         }else{
             assert(rawReference==all.gyro);
             for(unsigned j=0;j<4;++j){
                 const auto& a=gravityReference[j];const auto& b=all.gravity[j];
                 assert(a.sum==b.sum&&a.final==b.final&&a.stress==b.stress&&a.after==b.after&&a.accept==b.accept);
             }
         }
         std::printf("long clone hz=%u steps=%u seed=%u accepted=%u skipped=%u invalid=%u rmse_deg=%.8g raw_rmse_deg=%.8g final_deg=%.8g raw_final_deg=%.8g bias_deg_s=%.8g max_deg=%.8g noise=%s bias_nees=%.8g bias_reported_norm_sd_deg_s=%.8g\n",
             hz,seeds*steps,all.seed,all.accept,all.skip,all.invalid,
             deg*std::sqrt(all.sum/(seeds*steps)),deg*std::sqrt(all.gyro/(seeds*steps)),
             deg*std::sqrt(all.final/seeds),deg*std::sqrt(all.gyroFinal/seeds),
             deg*std::sqrt(all.bias/seeds),deg*all.maxAngle,shared?"shared":"independent",
             all.biasNeesSum/seeds,deg*std::sqrt(all.biasTrace/seeds));
     }
 }
