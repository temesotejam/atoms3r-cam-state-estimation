#include "async_imu.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace ase;
struct Event {uint64_t t; bool gyro; Vec3 v;};
static constexpr uint64_t base=1000000;
static const Vec3 bias={.01f,-.02f,.03f}, w0={.3f,-.2f,.1f};
static AsyncTilt seed(){AsyncTilt f;assert(f.reset({1,0,0,0},bias)&&f.gyro(base,w0));return f;}
static bool feed(AsyncTilt& f,const Event& e){return e.gyro?f.gyro(e.t,e.v):f.accel(e.t,e.v);}
static double error(Quat a,Quat b){
  const double dot=double(a.w)*b.w+double(a.x)*b.x+double(a.y)*b.y+double(a.z)*b.z;
  const double s=dot<0?-1:1;
  const double dw=a.w-s*b.w,dx=a.x-s*b.x,dy=a.y-s*b.y,dz=a.z-s*b.z;
  const double sw=a.w+s*b.w,sx=a.x+s*b.x,sy=a.y+s*b.y,sz=a.z+s*b.z;
  return 4*std::atan2(std::sqrt(dw*dw+dx*dx+dy*dy+dz*dz),std::sqrt(sw*sw+sx*sx+sy*sy+sz*sz))*180/3.141592653589793;
}
struct Stats {unsigned time=0,corrections=0,angle=0;double maxAngle=0;};
static void compare(Stats& s,const AsyncTilt& f,const AsyncTilt& ref,uint64_t now){
  AsyncPoseState a,b;assert(f.snapshot(now,a)&&ref.snapshot(now,b));
  s.time+=(a.stateUs!=b.stateUs||a.gyroUs!=b.gyroUs);
  s.corrections+=f.corrections()!=ref.corrections();
  const double d=error(a.q,b.q);s.angle+=d>1e-5;s.maxAngle=std::max(s.maxAngle,d);
}
int main(){
  Stats all,success,gyro;unsigned cases=0,falseAccel=0,falseAdvanced=0,maxEvents=0;
  for(unsigned gp:{1000u,2500u,5000u,10000u})
  for(unsigned ap:{2500u,5000u,10000u})
  for(unsigned phase:{0u,1u})
  for(unsigned bad:{0u,1u,2u})
  for(unsigned end=500;end<=20000;end+=500)
  for(float rate:{1.f,6.f}){
    ++cases;std::vector<Event> events;
    for(unsigned t=gp;t<=end;t+=gp)events.push_back({base+t,true,{rate*(t/gp%2?1.f:-1.f),.4f,-.2f}});
    unsigned i=0;
    for(unsigned t=phase?ap/2:ap;t<=end;t+=ap,++i){
      const bool invalid=bad==1?i%3==1:bad==2?i%2==0:false;
      events.push_back({base+t,false,invalid?Vec3{0,0,1.4f}:Vec3{.6f,0,.8f}});
    }
    std::stable_sort(events.begin(),events.end(),[](const Event& a,const Event& b){return a.t<b.t;});
    maxEvents=std::max(maxEvents,unsigned(events.size()));
    auto ref=seed();std::vector<Event> ok;
    for(const auto& e:events){
      AsyncPoseState before,after;assert(ref.snapshot(e.t,before));
      const bool accepted=feed(ref,e);assert(ref.snapshot(e.t,after));
      if(accepted)ok.push_back(e);
      else if(!e.gyro){++falseAccel;falseAdvanced+=after.stateUs!=before.stateUs;}
      else assert(false);
    }
    auto a=seed(),b=seed(),c=seed();
    for(const auto& e:events){feed(a,e);if(e.gyro)assert(feed(c,e));}
    for(const auto& e:ok)feed(b,e);
    compare(all,a,ref,base+end);compare(success,b,ref,base+end);compare(gyro,c,ref,base+end);
  }
  assert(!all.time&&!all.corrections&&!all.angle&&all.maxAngle==0);
  assert(success.time&&success.corrections&&success.angle&&gyro.time&&gyro.angle&&falseAdvanced);
  std::printf("cases=%u falseAccel=%u falseAdvanced=%u maxEvents=%u eventSize=%zu\n",cases,falseAccel,falseAdvanced,maxEvents,sizeof(Event));
  for(const auto& s:{all,success,gyro})std::printf("time=%u corrections=%u angle=%u max_deg=%.9f\n",s.time,s.corrections,s.angle,s.maxAngle);
}
