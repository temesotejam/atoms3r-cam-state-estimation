#include "tilt.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace ase;
static constexpr float pi=3.14159265358979323846f;
float roll(Quat q){return std::atan2(2*(q.w*q.x+q.y*q.z),1-2*(q.x*q.x+q.y*q.y))*180/pi;}
float pitch(Quat q){return std::asin(2*(q.w*q.y-q.z*q.x))*180/pi;}
float yaw(Quat q){return std::atan2(2*(q.w*q.z+q.x*q.y),1-2*(q.y*q.y+q.z*q.z))*180/pi;}
Tilt sim(int stride,int count,Quat q,Vec3 a,Vec3 w={0,0,0},Vec3 bias={0,0,0}){
  Tilt f; assert(f.reset(q,bias));
  for(int i=0;i<=count;++i){assert(f.gyro(uint64_t(i)*2500,w));if(i%stride==0)f.accel(uint64_t(i)*2500,a);}
  return f;
}
int main(){
  const Quat q={std::cos(pi/18),std::sin(pi/18),0,0}, id={1,0,0,0};
  const auto a=sim(1,800,q,{0,0,1}),b=sim(2,800,q,{0,0,1});
  assert(std::fabs(roll(a.q())-0.36641f)<0.001f&&std::fabs(roll(b.q())-0.36276f)<0.001f);
  assert(a.corrections()==800&&b.corrections()==400);
  const auto z=sim(2,400,id,{0,0,1},{0,0,pi/2});assert(std::fabs(yaw(z.q())-90)<0.002f);
  const auto drift=sim(2,4000,id,{0,0,1},{0,0,pi/180});assert(std::fabs(yaw(drift.q())-10)<0.002f);
  const auto cal=sim(2,4000,id,{0,0,1},{0,0,pi/180},{0,0,pi/180});assert(std::fabs(yaw(cal.q()))<1e-6f);
  const auto falseTilt=sim(2,2000,id,{0.3f,0,std::sqrt(0.91f)});assert(std::fabs(pitch(falseTilt.q())+17.45684f)<0.01f);
  const auto reject=sim(2,800,id,{0.4f,0,1.2f});assert(reject.corrections()==0);
  Tilt f; assert(!f.fresh(0));assert(f.gyro(0,{0,0,0}));assert(!f.accel(0,{0,0,1}));
  assert(f.gyro(2500,{0,0,0}));assert(f.accel(2500,{0,0,1}));
  assert(!f.accel(2500,{0,0,1})&&!f.accel(0,{0,0,1})&&!f.gyro(2500,{0,0,0}));
  assert(f.fresh(22500)&&!f.fresh(22501)&&!f.fresh(2499));
  assert(!f.gyro(22501,{0,0,0})&&!f.gyro(25000,{0,0,0})&&!f.fresh(25000));
  assert(!f.reset({0,0,0,0}));assert(f.reset());
  assert(!f.gyro(0,{std::numeric_limits<float>::quiet_NaN(),0,0}));assert(!f.fresh(0));
  for(auto v:{a.q(),b.q(),z.q(),drift.q(),cal.q(),falseTilt.q(),reject.q()})assert(std::fabs(v.w*v.w+v.x*v.x+v.y*v.y+v.z*v.z-1)<1e-6f);
  std::printf("roll400=%.6f roll200=%.6f yaw90=%.6f yawDrift=%.6f falsePitch=%.6f sizeofTilt=%zu PASS\n",roll(a.q()),roll(b.q()),yaw(z.q()),yaw(drift.q()),pitch(falseTilt.q()),sizeof(Tilt));
}
