#include "visual_information_qr.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <cstdint>
using namespace ase;
static uint32_t seed=59001;
static double rnd(){seed=1664525u*seed+1013904223u;return seed/4294967296.;}
int main(){
    double maxEnergy=0,maxRhs=0; unsigned checks=0;
    for(unsigned k=0;k<1200;++k){
        VisualQrScratch w{}; unsigned n=2*(10+k%7);double scale=k<600?1.:.1;
        for(unsigned i=0;i<n/2;++i){
            double x=scale*((int(i%4)-1.5)*.23+(rnd()-.5)*.03),y=scale*((int(i/4)-1.5)*.17+(rnd()-.5)*.03);
            double a[2][6]={{145,0,-145*x,-145*x*y,145*(1+x*x),-145*y},{0,152,-152*y,-152*(1+y*y),152*x*y,152*x}};
            for(unsigned t=0;t<2;++t){double b=rnd()-.5;for(unsigned j=0;j<6;++j){w.a[2*i+t][j]=float(a[t][j]*std::sqrt(12.));b+=a[t][j]*.001*(int(j)-2);}w.a[2*i+t][6]=float(b*std::sqrt(12.));}
        }
        double v[7][32]={};for(unsigned j=0;j<7;++j)for(unsigned i=0;i<n;++i)v[j][i]=w.a[i][j];
        // Independent double modified Gram-Schmidt with reorthogonalization.
        for(unsigned j=0;j<3;++j){double ss=0;for(unsigned i=0;i<n;++i)ss+=v[j][i]*v[j][i];for(unsigned i=0;i<n;++i)v[j][i]/=std::sqrt(ss);
            for(unsigned l=j+1;l<7;++l)for(int rep=0;rep<2;++rep){double d=0;for(unsigned i=0;i<n;++i)d+=v[j][i]*v[l][i];for(unsigned i=0;i<n;++i)v[l][i]-=d*v[j][i];}}
        auto r=compressVisualRows(w,n);assert(r.status==VisualQrStatus::candidate&&r.rank==3&&r.rotations<=171);++checks;
        for(unsigned j=0;j<3;++j){double e=0,b=0,eg=0,bg=0,bb=0;for(unsigned i=0;i<n;++i){e+=v[j+3][i]*v[j+3][i];b+=v[j+3][i]*v[6][i];bb+=v[6][i]*v[6][i];}for(unsigned i=0;i<r.rank;++i){eg+=double(r.row[i][j])*r.row[i][j];bg+=double(r.row[i][j])*r.row[i][3];}
            double de=std::abs(eg-e)/e,db=std::abs(bg-b)/std::sqrt(e*bb);if(de>maxEnergy)maxEnergy=de;if(db>maxRhs)maxRhs=db;assert(de<.002&&db<.002);++checks;}
    }
    VisualQrScratch a{};a.a[0][0]=a.a[1][1]=a.a[2][2]=10;a.a[0][3]=10;a.a[3][4]=2;a.a[3][5]=4;a.a[3][6]=3;
    auto b=a;auto r=compressVisualRows(b,32);assert(r.rank==1&&r.status==VisualQrStatus::candidate&&std::abs(r.row[0][1]*r.row[0][2]-8)<1e-5);++checks;
    a.a[3][4]=a.a[3][5]=0;b=a;assert(compressVisualRows(b,32).status==VisualQrStatus::noRotation);++checks;
    a.a[2][2]=0;b=a;assert(compressVisualRows(b,32).status==VisualQrStatus::translationDegenerate);++checks;
    a.a[0][0]=std::numeric_limits<float>::quiet_NaN();assert(compressVisualRows(a,32).status==VisualQrStatus::invalid);++checks;
    assert(compressVisualRows(a,33).status==VisualQrStatus::invalid);++checks;
    std::printf("checks=%u max axis energy rel=%g max rhs normalized=%g sizeof scratch/result=%zu/%zu\n",checks,maxEnergy,maxRhs,sizeof(VisualQrScratch),sizeof(VisualQrResult));
}
