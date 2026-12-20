#pragma once
#include <cmath>
#include <cstdint>
namespace ase {
struct Vec3 { float x,y,z; };
struct Quat { float w,x,y,z; };
inline bool finite(Vec3 a) { return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z); }
inline bool normalize(Quat& q) {
  const float n=q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z;
  if (!(n>0.f)||!std::isfinite(n)) return false;
  const float s=1.f/std::sqrt(n);
  q={q.w*s,q.x*s,q.y*s,q.z*s}; return true;
}
class Tilt {
  Quat q_={1,0,0,0}; Vec3 bias_={0,0,0}; float kp_=2;
  uint64_t tg_=0,ta_=0; uint32_t corrections_=0;
  bool valid_=true, have_g_=false, have_a_=false;
  bool step(Vec3 d) {
    const Quat q=q_;
    Quat p={q.w-0.5f*(q.x*d.x+q.y*d.y+q.z*d.z),
      q.x+0.5f*(q.w*d.x+q.y*d.z-q.z*d.y),
      q.y+0.5f*(q.w*d.y+q.z*d.x-q.x*d.z),
      q.z+0.5f*(q.w*d.z+q.x*d.y-q.y*d.x)};
    if (!normalize(p)) { valid_=false; return false; }
    q_=p; return true;
  }
public:
  bool reset(Quat q={1,0,0,0},Vec3 bias={0,0,0},float kp=2) {
    *this=Tilt{};
    if (!normalize(q)||!finite(bias)||!std::isfinite(kp)||kp<0||kp>10) { valid_=false; return false; }
    q_=q; bias_=bias; kp_=kp; return true;
  }
  bool gyro(uint64_t t,Vec3 w) {
    if (!valid_||!finite(w)||(have_g_&&t<=tg_)) return false;
    if (!have_g_) { have_g_=true; tg_=t; return true; }
    if(t-tg_>20000) { valid_=false; return false; }
    const float dt=float(t-tg_)*1e-6f;
    if(!step({(w.x-bias_.x)*dt,(w.y-bias_.y)*dt,(w.z-bias_.z)*dt})) return false;
    tg_=t; return true;
  }
  bool accel(uint64_t t,Vec3 a) {
    if(!valid_||!have_g_||t!=tg_||!finite(a)||(have_a_&&t<=ta_)) return false;
    const uint64_t du=have_a_?t-ta_:0; have_a_=true; ta_=t;
    const float n2=a.x*a.x+a.y*a.y+a.z*a.z;
    if(!du||du>20000||n2<0.81f||n2>1.21f||!std::isfinite(n2)) return false;
    const float s=kp_*float(du)*1e-6f/std::sqrt(n2);
    const Quat q=q_;
    const Vec3 h={2*(q.x*q.z-q.w*q.y),2*(q.y*q.z+q.w*q.x),1-2*(q.x*q.x+q.y*q.y)};
    if(!step({s*(a.y*h.z-a.z*h.y),s*(a.z*h.x-a.x*h.z),s*(a.x*h.y-a.y*h.x)})) return false;
    ++corrections_; return true;
  }
  Quat q() const {return q_;}
  bool fresh(uint64_t now) const {return valid_&&have_g_&&now>=tg_&&now-tg_<=20000;}
  uint32_t corrections() const {return corrections_;}
};
}
