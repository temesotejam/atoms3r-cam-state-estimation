#include "boot_atomic_state.hpp"
#include "boot_pose_freshness.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <initializer_list>
using namespace ase;
using Box=BootAtomicState<AsyncTilt,BootPoseValue,std::mutex>;
struct Clock {uint64_t now;unsigned calls;uint64_t operator()(){++calls;return now;}};
static bool eq(Quat a,Quat b){return a.w==b.w&&a.x==b.x&&a.y==b.y&&a.z==b.z;}
int main(){
  const uint64_t t=3000000;const Vec3 w={0,0.2f,0},a={0,0,1};
  unsigned cases=0,legacyFalse=0,guardFalse=0,accepted=0,staleCommit=0;
  for(uint64_t d=0;d<=20000;d+=500)for(uint64_t delay=0;delay<=10000;delay+=500){
    Box b;AsyncTilt s;BootStateStamp tok{};BootPoseValue p{};Clock c{t,0};
    assert(s.reset({1,0,0,0},{0,0,0})&&s.gyro(t,w));
    assert(b.reset(1)&&b.begin(1,1)&&b.prepare(1,1,tok)&&makeBootPoseValue(s,1,t,p));
    assert(b.boot(1,tok,s,p,t-2000000,t+20000,t,t,0,c));
    assert(b.checkout(s,tok));
    if(d){(void)s.accel(t+d,a);} // rejected first correction still advances state time
    assert(makeBootPoseValue(s,1,t+d,p)&&p.sampleUs==t+d&&p.gyroUs==t);
    c.now=t+d+delay;assert(b.normal(tok,s,p,c));
    if(!s.fresh(c.now))++staleCommit;
    for(uint64_t readLag=0;readLag<=25000;readLag+=5000)for(uint64_t age: {uint64_t(1000),uint64_t(5000),uint64_t(20000)})
    for(uint64_t gyroAge: {uint64_t(5000),uint64_t(10000),uint64_t(20000)}){
      c.now=t+d+delay+readLag;BootPoseValue old{},fresh{};
      const bool legacy=b.read(1,age,c,old);const unsigned before=c.calls;
      const bool got=readFreshBootPose(b,1,age,gyroAge,c,fresh);assert(c.calls==before+1);
      const bool want=s.fresh(c.now)&&c.now-(t+d)<=age&&c.now-t<=gyroAge;
      assert(legacy==(c.now-(t+d)<=age));
      if(legacy&&!want)++legacyFalse;
      if(got&&!want)++guardFalse;
      assert(got==want);if(got){++accepted;assert(eq(fresh.q,s.q())&&fresh.gyroUs==t);}else assert(!fresh.valid());
      ++cases;
    }
    assert(b.gap(1)&&!readFreshBootPose(b,1,20000,20000,c,p)&&!p.valid());
  }
  Box empty;BootPoseValue p{};Clock c{t,0};
  assert(!readFreshBootPose(empty,1,20000,0,c,p)&&!readFreshBootPose(empty,1,20000,20001,c,p)&&c.calls==0);
  std::printf("cases=%u legacy_false=%u guard_false=%u accepted=%u stale_commit=%u state=%zu value=%zu box=%zu\n",cases,legacyFalse,guardFalse,accepted,staleCommit,sizeof(AsyncTilt),sizeof(BootPoseValue),sizeof(Box));
}
