#include "visual_information_qr.hpp"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <limits>
using namespace ase;
static uint32_t seed=63001;
static double rnd(){seed=1664525u*seed+1013904223u;return seed/4294967296.;}
int main(){
    double maxErr=0;unsigned cases=0;
    // Known orthogonal residual: build in canonical coordinates, then apply
    // independent double row rotations before rounding to float input.
    for(unsigned n=6;n<=32;++n)for(unsigned rank=0;rank<=3;++rank)for(unsigned k=0;k<50;++k){
        double a[32][7]={},expected=0;
        for(unsigned i=0;i<3;++i)a[i][i]=10+i;
        for(unsigned j=0;j<3;++j){for(unsigned i=0;i<3;++i)a[i][j+3]=rnd()-0.5;
            if(j<rank)a[j+3][j+3]=5+j;}
        for(unsigned i=0;i<n;++i){a[i][6]=2*rnd()-1;if(i>=3+rank)expected+=a[i][6]*a[i][6];}
        for(unsigned t=0;t<3*n;++t){unsigned i=t%n,j=(i+1+t/n)%n;
            const double ang=6*rnd(),c=std::cos(ang),s=std::sin(ang);
            for(unsigned l=0;l<7;++l){double u=a[i][l],v=a[j][l];a[i][l]=c*u+s*v;a[j][l]=c*v-s*u;}}
        VisualQrScratch w{};for(unsigned i=0;i<n;++i)for(unsigned j=0;j<7;++j)w.a[i][j]=float(a[i][j]);
        auto r=compressVisualRows(w,n);
        assert(r.status==(rank?VisualQrStatus::candidate:VisualQrStatus::noRotation));
        assert(r.rank==rank&&r.tailDof==n-3-rank);
        double err=std::abs(r.tailSsq-expected);if(err>maxErr)maxErr=err;
        assert(err<1e-4*(1+expected));++cases;
    }
    VisualQrScratch a{};a.a[0][0]=a.a[1][1]=a.a[2][2]=10;
    a.a[3][3]=10;a.a[4][4]=1e-6f;a.a[4][6]=2;
    auto w=a;auto r=compressVisualRows(w,6);
    // A discarded weak column can explain this tail with a huge coefficient.
    assert(r.rank==1&&r.tailDof==2&&r.tailSsq==4);
    w=a;r=compressVisualRows(w,4);assert(r.rank==1&&r.tailDof==0&&r.tailSsq==0);
    w=a;w.a[2][2]=0;r=compressVisualRows(w,6);assert(r.status==VisualQrStatus::translationDegenerate&&r.tailDof==0&&r.tailSsq==0);
    w=a;w.a[4][6]=std::numeric_limits<float>::infinity();r=compressVisualRows(w,6);assert(r.status==VisualQrStatus::invalid&&r.tailDof==0&&r.tailSsq==0);
    w=a;w.a[4][6]=1e6f;r=compressVisualRows(w,6);assert(std::isfinite(r.tailSsq)&&r.tailSsq>9.9e11f);
    std::printf("cases=%u edge=5 max_abs_tail_error=%g scratch/result=%zu/%zu\n",cases,maxErr,sizeof(VisualQrScratch),sizeof(VisualQrResult));
}
