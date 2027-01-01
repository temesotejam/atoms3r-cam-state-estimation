#pragma once
#include "async_imu.hpp"
namespace ase {
// Diagnostic startup only. Caller explicitly asserts physical rest.
// Host read timestamps, not sensor acquisition timestamps.
class RestWindow {
  RestMean g_,a_;
  uint64_t start_=0,firstG_=0,firstA_=0,lastG_=0,lastA_=0;
  bool active_=false;
public:
  enum class Status { collecting, ready, rejected };
  void start(uint64_t t) {*this=RestWindow{};start_=t;active_=true;}
  bool timely(uint64_t t) const {
    return active_&&t>=start_&&t-start_<=3000000
      &&(!g_.n||(t>=lastG_&&t-lastG_<=20000))
      &&(!a_.n||(t>=lastA_&&t-lastA_<=40000));
  }
  Status feed(uint64_t t,bool gyro,Vec3 w,bool accel,Vec3 v,Quat& q,Vec3& bias) {
    return feedImpl(t,gyro,w,accel,v,q,bias,false);
  }
  // Opt-in candidate: both streams must actually span at least two seconds.
  // Still host-read timestamps, not proof of continuous physical rest.
  Status feedCovered(uint64_t t,bool gyro,Vec3 w,bool accel,Vec3 v,Quat& q,Vec3& bias) {
    return feedImpl(t,gyro,w,accel,v,q,bias,true);
  }
private:
  Status feedImpl(uint64_t t,bool gyro,Vec3 w,bool accel,Vec3 v,Quat& q,Vec3& bias,bool covered) {
    constexpr float rad=0.017453292519943295f;
    if(!timely(t)) {active_=false;return Status::rejected;}
    if(gyro) {
      const float n=w.x*w.x+w.y*w.y+w.z*w.z;
      if(!finite(w)||n>9*rad*rad||(g_.n&&t<=lastG_)||!g_.add(w)) {active_=false;return Status::rejected;}
      if(g_.n==1)firstG_=t;
      lastG_=t;
    }
    if(accel) {
      const float n=v.x*v.x+v.y*v.y+v.z*v.z;
      if(!finite(v)||n<0.81f||n>1.21f||(a_.n&&t<=lastA_)||!a_.add(v)) {active_=false;return Status::rejected;}
      if(a_.n==1)firstA_=t;
      lastA_=t;
    }
    if(!gyro||g_.n<100||a_.n<50||t-firstG_<2000000||t-firstA_<2000000)return Status::collecting;
    if(covered&&lastA_-firstA_<2000000)return Status::collecting;
    active_=false;
    if(!(g_.variance()<=0.04f*rad*rad&&a_.variance()<=0.0004f)||!gravity_initial(a_.mean,q))return Status::rejected;
    bias=g_.mean;return Status::ready;
  }
};
}
