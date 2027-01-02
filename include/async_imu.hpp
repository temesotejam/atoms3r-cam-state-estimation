#pragma once
#include "tilt.hpp"
namespace ase {
// Body-to-world rotation, gravity observation in g, gyro in rad/s.
// Shortest rotation maps measured static +g to world +Z; absolute yaw unknown.
inline bool gravity_initial(Vec3 a, Quat& q) {
  if (!finite(a)) return false;
  const float r=std::hypot(a.x,a.y), n=std::hypot(r,a.z);
  if (!(n>=0.9f&&n<=1.1f)) return false;
  if (r==0) {q=a.z>0?Quat{1,0,0,0}:Quat{0,1,0,0};return true;}
  const float h=0.5f*std::atan2(r,a.z), s=std::sin(h);
  q={std::cos(h),s*(a.y/r),-s*(a.x/r),0};return normalize(q);
}
// Caller must supply a known stationary interval. These checks cannot prove rest.
struct RestMean {
  Vec3 mean={0,0,0}; float m2=0; uint32_t n=0;
  bool add(Vec3 v) {
    if (!finite(v)||n>=10000) return false;
    ++n; const Vec3 d={v.x-mean.x,v.y-mean.y,v.z-mean.z};
    mean={mean.x+d.x/n,mean.y+d.y/n,mean.z+d.z/n};
    m2+=d.x*(v.x-mean.x)+d.y*(v.y-mean.y)+d.z*(v.z-mean.z);return true;
  }
  float variance() const {return n>1?m2/(n-1):0;}
};
// Independent events in nondecreasing host observation time. No replay of late data.
// Prediction uses the last real gyro (zero-order hold); virtual predictions do not
// refresh gyro freshness. Keep Tilt unchanged as the original synchronous baseline.
// Snapshot is a value copy from the single estimator-owner task.
struct AsyncPoseState { uint64_t stateUs, gyroUs; Quat q; };
class AsyncTilt {
  Tilt f_; Vec3 held_={0,0,0}; uint64_t t_=0,g_=0,a_=0;
  bool have_g_=false,have_a_=false,ready_=false;
  bool advance(uint64_t t) {
    if (!ready_||!have_g_||t<t_) return false;
    if (t-g_>20000) {ready_=false;return false;}
    if (t==t_) return true;
    if (!f_.gyro(t,held_)) {ready_=false;return false;}
    t_=t;return true;
  }
public:
  bool reset(Quat q,Vec3 bias,float kp=2) {
    *this=AsyncTilt{}; ready_=f_.reset(q,bias,kp);return ready_;
  }
  bool gyro(uint64_t t,Vec3 w) {
    if (!ready_||!finite(w)||(have_g_&&(t<=g_||t<t_))) return false;
    if (!have_g_) {if(!f_.gyro(t,w))return false;have_g_=true;t_=t;}
    else if(!advance(t))return false;
    held_=w;g_=t;return true;
  }
  bool accel(uint64_t t,Vec3 v) {
    if(!finite(v)||(have_a_&&t<=a_)||!advance(t))return false;
    have_a_=true;a_=t;return f_.accel(t,v);
  }
  bool fresh(uint64_t now) const {return ready_&&have_g_&&now>=t_&&now-g_<=20000&&f_.fresh(now);}
  // now is the common host clock; neither timestamp is an exposure/sample time.
  bool snapshot(uint64_t now,AsyncPoseState& out) const {
    if(!fresh(now))return false;
    out={t_,g_,f_.q()};return true;
  }
  // Diagnostic for strict replay; false means no accepted accel timestamp yet.
  bool lastAccelUs(uint64_t& out) const {if(!have_a_)return false;out=a_;return true;}
  Quat q() const {return f_.q();}
  uint32_t corrections() const {return f_.corrections();}
};
}
