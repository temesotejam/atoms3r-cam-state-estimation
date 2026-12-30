// #235: FP32 SO(3) right Jacobian coefficient stability. Standalone host test.
// g++ -std=c++11 -O2 -ffp-contract=off -Wall -Wextra gyro_jr_fp32_host.cpp -o /tmp/jr && /tmp/jr
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <algorithm>
struct Coeff { float a,b; };
static Coeff coefficients(float t, float cutoff) {
    const float s=t*t;
    if(t<=cutoff) return {0.5f+s*(-1.f/24.f+s/720.f),1.f/6.f+s*(-1.f/120.f+s/5040.f)};
    return {(1.f-std::cos(t))/s,(t-std::sin(t))/(s*t)};
}
static void reference(double t,double& a,double& b) {
    const double s=t*t;
    if(t<0.2) {
        a=0.5+s*(-1./24.+s*(1./720.+s*(-1./40320.+s/3628800.)));
        b=1./6.+s*(-1./120.+s*(1./5040.+s*(-1./362880.+s/39916800.)));
    } else { a=(1.-std::cos(t))/s; b=(t-std::sin(t))/(s*t); }
}
static uint32_t rng=235;
static float rand01(){rng=rng*1664525u+1013904223u;return float(rng>>8)/16777216.f;}
static void trial(float t,float cutoff,double& ma,double& mb,double& mj,double& mc) {
    const auto c=coefficients(t,cutoff);
    double a,b; reference(t,a,b);
    assert(std::isfinite(c.a)&&std::isfinite(c.b));
    const double da=double(c.a)-a,db=double(c.b)-b;
    ma=std::max(ma,std::abs(da)); mb=std::max(mb,std::abs(db));
    // For fixed angle, Frobenius coefficient-only error of Jr = I-A[v]x+B[v]x^2.
    const double e=std::sqrt(2.*da*da*t*t+2.*db*db*t*t*t*t);
    mj=std::max(mj,e);
    // Bound for one interval: ||delta J * delta bias|| <= ||delta Jr||F * dt * ||db||.
    mc=std::max(mc,e*0.005*0.5*180./3.14159265358979323846);
}
int main(){
    for(float cutoff: {0.001f,0.05f,0.1f,0.2f,0.5f}) {
        double ma=0,mb=0,mj=0,mc=0; unsigned n=0,series=0;
        rng=235;
        for(int i=0;i<=20000;++i){
            const float t=float(std::pow(10.,-8.+8.5*i/20000.));
            trial(t,cutoff,ma,mb,mj,mc);++n;series+=t<=cutoff;
        }
        for(int i=0;i<20000;++i){
            // Typical/stress inputs: 1-5 ms, 0-40 rad/s, not sensor samples.
            const float t=(0.001f+0.004f*rand01())*(40.f*rand01());
            trial(t,cutoff,ma,mb,mj,mc);++n;series+=t<=cutoff;
        }
        for(float t: {0.f,std::nextafter(cutoff,0.f),cutoff,std::nextafter(cutoff,1.f)}){
            trial(t,cutoff,ma,mb,mj,mc);++n;series+=t<=cutoff;
        }
        std::printf("cutoff %.3f n %u series %u maxA %.9g maxB %.9g maxJ %.9g boundDeg %.9g\n",cutoff,n,series,ma,mb,mj,mc);
        if(cutoff==0.2f) assert(mj<2e-6 && ma<2e-6 && mb<2e-6);
    }
}
