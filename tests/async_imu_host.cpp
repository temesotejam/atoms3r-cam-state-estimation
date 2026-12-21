#include "async_imu.hpp"
#include <cassert>
#include <cstdio>
using namespace ase;
int main(){
  constexpr float pi=3.14159265358979323846f;
  for(unsigned phase=0;phase<10;++phase){
    AsyncTilt f; assert(f.reset({std::cos(pi/18),std::sin(pi/18),0,0},{0,0,0}));
    for(unsigned ms=0;ms<1000;++ms){if(ms%5==0)assert(f.gyro(ms*1000,{0,0,0}));if(ms%10==phase)f.accel(ms*1000,{0,0,1});}
    assert(f.corrections()==99);
    const auto q=f.q(); const float roll=std::atan2(2*(q.w*q.x+q.y*q.z),1-2*(q.x*q.x+q.y*q.y))*180/pi;
    assert(roll>2.6f&&roll<2.9f);std::printf("phase=%u corrections=%u roll=%.5f\n",phase,f.corrections(),roll);
  }
  for(int i=-180;i<=180;++i){const float t=i*pi/180;Vec3 a={std::sin(t),0,std::cos(t)};Quat q;assert(gravity_initial(a,q));assert(std::fabs(2*(q.x*q.z-q.w*q.y)-a.x)<1e-6f);assert(std::fabs(1-2*(q.x*q.x+q.y*q.y)-a.z)<1e-6f);}
  Quat q;assert(gravity_initial({0,0,-1},q)&&q.x==1);assert(!gravity_initial({0,0,0},q));
  RestMean m;for(int i=0;i<200;++i)assert(m.add({0,0,0.5f*pi/180}));assert(m.variance()<1e-12f);
  AsyncTilt f;assert(f.reset({1,0,0,0},m.mean));assert(f.gyro(0,m.mean));
  for(unsigned i=1;i<=2000;++i){assert(f.gyro(i*5000,m.mean));if(i%2==1)f.accel(i*5000+1000,{0,0,1});}
  assert(std::fabs(f.q().z)<1e-7f);assert(!f.gyro(10000000,m.mean));assert(!f.accel(9999000,{0,0,1}));
  assert(f.fresh(10020000));assert(!f.fresh(10020001));assert(!f.accel(10020001,{0,0,1}));assert(!f.gyro(10025000,m.mean));
  assert(f.reset({1,0,0,0},{0,0,0}));assert(f.gyro(0,{0,0,pi/2}));for(unsigned i=1;i<=200;++i){f.accel(i*5000-2000,{0,0,1});assert(f.gyro(i*5000,{0,0,pi/2}));}assert(std::fabs(f.q().z-std::sqrt(0.5f))<1e-5f);
  std::printf("sizeofAsync=%zu sizeofTilt=%zu sizeofRestMean=%zu PASS\n",sizeof(AsyncTilt),sizeof(Tilt),sizeof(RestMean));
}
