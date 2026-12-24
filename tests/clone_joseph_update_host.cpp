#include "clone_joseph_update.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <limits>
#include <random>
using namespace ase;
int main(){
    std::mt19937 gen(66001);std::uniform_real_distribution<double> d(-1,1);
    CloneUpdateScratch w{};CloneCorrection out{};double worst=0,worstDx=0,worstS=0;CloneInnovationSnapshot diag{};
    for(unsigned it=0;it<900;++it){
        const unsigned r=1+it%3;const double scale=it%2?30:300;
        double l[12][12]={};for(unsigned i=0;i<12;++i)for(unsigned j=0;j<=i;++j)l[i][j]=.003*d(gen)+(i==j?.01:0);
        CloneCovariance p{};double ref[12][12]={},dx[12]={};
        for(unsigned i=0;i<12;++i)for(unsigned j=0;j<=i;++j){double s=0;for(unsigned k=0;k<12;++k)s+=l[i][k]*l[j][k];p.p[i][j]=p.p[j][i]=float(s);ref[i][j]=ref[j][i]=p.p[i][j];}
        float h[3][6]={},z[3]={};for(unsigned a=0;a<r;++a){z[a]=float(.1*d(gen));for(float& x:h[a])x=float(scale*d(gen));}
        // Independent double sequential scalar Kalman updates, unit noise, fixed linearization.
        double nis=0;
        for(unsigned a=0;a<r;++a){double u[12]={},s=1,y=z[a];for(unsigned k=0;k<6;++k)y-=h[a][k]*dx[k+6];
            for(unsigned i=0;i<12;++i)for(unsigned k=0;k<6;++k)u[i]+=ref[i][k+6]*h[a][k];
            for(unsigned k=0;k<6;++k)s+=h[a][k]*u[k+6];
            nis+=y*y/s;
            for(unsigned i=0;i<12;++i){dx[i]+=u[i]*y/s;for(unsigned j=0;j<12;++j)ref[i][j]-=u[i]*u[j]/s;}}
        // Independent double reset using skew-matrix product.
        double g[12][12]={};for(unsigned i=0;i<12;++i)g[i][i]=1;
        for(unsigned o=0;o<12;o+=3)if(o!=3){const double x=dx[o],y=dx[o+1],zv=dx[o+2],t=std::sqrt(x*x+y*y+zv*zv);const double a=t<1e-4?.5-t*t/24:(1-std::cos(t))/(t*t),b=t<1e-4?1./6-t*t/120:(t-std::sin(t))/(t*t*t);const double m[3][3]={{0,-zv,y},{zv,0,-x},{-y,x,0}};for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){g[o+i][o+j]-=a*m[i][j];for(unsigned k=0;k<3;++k)g[o+i][o+j]+=b*m[i][k]*m[k][j];}}
        assert(cloneJosephUpdate(p,h,z,r,12,.3f,w,out)==CloneUpdateStatus::accepted);assert(std::abs(out.nis-nis)<1e-5);
        CloneCorrection baseline=out;
        assert(cloneJosephUpdateWithDiagnostic(p,h,z,r,12,.3f,w,out,&diag)==CloneUpdateStatus::accepted);
        assert(std::memcmp(&baseline,&out,sizeof out)==0);
        assert(diag.rank==r&&diag.nis==out.nis);
        for(unsigned i=0;i<3;++i){
            assert(diag.z[i]==(i<r?z[i]:0.f));
            for(unsigned j=0;j<3;++j){
                assert(diag.s[i][j]==diag.s[j][i]);
                if(i>=r||j>=r){assert(diag.s[i][j]==0);continue;}
                double exact=i==j?1.:0., scaleS=1.;
                for(unsigned a=0;a<6;++a)for(unsigned b=0;b<6;++b){
                    const double v=double(h[i][a])*p.p[a+6][b+6]*h[j][b];
                    exact+=v;scaleS+=std::abs(v);
                }
                const double e=std::abs(diag.s[i][j]-exact)/scaleS;
                worstS=std::max(worstS,e);assert(e<2e-6);
            }
        }
        double maxRef=0,maxDiff=0;
        for(unsigned i=0;i<12;++i){worstDx=std::max(worstDx,std::abs(out.dx[i]-dx[i]));assert(out.covariance.p[i][i]>=0);for(unsigned j=0;j<12;++j){double s=0;for(unsigned k=0;k<12;++k)for(unsigned m=0;m<12;++m)s+=g[i][k]*ref[k][m]*g[j][m];maxRef=std::max(maxRef,std::abs(s));maxDiff=std::max(maxDiff,std::abs(out.covariance.p[i][j]-s));assert(out.covariance.p[i][j]==out.covariance.p[j][i]);}}
        worst=std::max(worst,maxDiff/maxRef);assert(maxDiff/maxRef<1e-4);
        CloneCorrection saved=out;float bad[3]={1000,1000,1000};assert(cloneJosephUpdate(p,h,bad,r,12,.3f,w,out)==CloneUpdateStatus::innovation);assert(std::memcmp(&saved,&out,sizeof out)==0);
        assert(cloneJosephUpdateWithDiagnostic(p,h,bad,r,12,.3f,w,out,&diag)==CloneUpdateStatus::innovation);
        assert(std::memcmp(&saved,&out,sizeof out)==0&&diag.rank==r&&diag.nis>12);
        for(unsigned i=0;i<r;++i)assert(diag.z[i]==bad[i]);
    }
    CloneCovariance p{};float h[3][6]={},z[3]={.1f,.1f,.1f};
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)if(i%3==j%3&&i/3!=1&&j/3!=1)p.p[i][j]=1;
    for(unsigned i=0;i<3;++i){h[i][i]=1;h[i][i+3]=-1;}
    assert(cloneJosephUpdate(p,h,z,3,12,.3f,w,out)==CloneUpdateStatus::accepted);assert(std::memcmp(&p,&out.covariance,sizeof p)==0);for(float x:out.dx)assert(x==0);
    p={};p.p[6][6]=1;h[0][0]=10000;h[0][3]=0;z[0]=0;
    assert(cloneJosephUpdate(p,h,z,1,12,.3f,w,out)==CloneUpdateStatus::accepted);assert(std::abs(out.covariance.p[6][6]/1e-8-1)<1e-5);
    h[0][0]=1;z[0]=1;CloneCorrection saved=out;
    assert(cloneJosephUpdate(p,h,z,1,12,.1f,w,out)==CloneUpdateStatus::correctionLimit);
    assert(cloneJosephUpdateWithDiagnostic(p,h,z,1,12,.1f,w,out,&diag)==CloneUpdateStatus::correctionLimit);
    assert(diag.rank==1&&diag.s[0][0]==2&&diag.z[0]==1&&diag.nis>0);
    assert(std::memcmp(&saved,&out,sizeof out)==0);
    assert(cloneJosephUpdateWithDiagnostic(p,h,z,0,12,.1f,w,out,&diag)==CloneUpdateStatus::invalid);
    assert(diag.rank==0&&diag.nis==0);
    // Deliberately indefinite prior (symmetric, nonnegative diagonal):
    // existing validation permits it, but innovation Cholesky must reject it.
    p={};p.p[6][6]=p.p[7][7]=1;p.p[6][7]=p.p[7][6]=2;
    h[0][0]=h[0][1]=0;h[0][0]=2;h[0][1]=-2;
    assert(cloneJosephUpdateWithDiagnostic(p,h,z,1,12,.1f,w,out,&diag)==CloneUpdateStatus::invalid);
    assert(diag.rank==0&&std::memcmp(&saved,&out,sizeof out)==0);
    p={};
    p.p[0][0]=std::numeric_limits<float>::quiet_NaN();assert(cloneJosephUpdate(p,h,z,1,12,.1f,w,out)==CloneUpdateStatus::invalid);
    assert(std::memcmp(&saved,&out,sizeof out)==0);
    std::printf("pre-gate snapshot max scaled S error %.9g sizeof %zu bytes\n",worstS,sizeof diag);
    std::printf("900 cases PASS; max relative P %.9g, max absolute dx %.9g; scratch %zu, output %zu bytes\n",worst,worstDx,sizeof w,sizeof out);
}
