#include "boot_pose_commit_policy.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
using namespace ase;
struct Clock {uint64_t now;unsigned calls;uint64_t operator()(){++calls;return now;}};
using Box=BootPoseAtomicState<std::mutex,5000,20000>;
static const Vec3 w={0,0.2f,0},a={0,0,1};
static void seed(AsyncTilt& s,uint64_t t){assert(s.reset({1,0,0,0},{0,0,0})&&s.gyro(t,w));}
int main(){
  const uint64_t t=3000000;
  unsigned cases=0,ok=0,stale=0,tailOnly=0,bootOk=0;
  for(uint64_t d=0;d<=20000;d+=500)for(uint64_t lag=0;lag<=10000;lag+=500)
  for(uint64_t tail=0;tail<=1000;tail+=100){
    Box b;AsyncTilt s;BootStateStamp tok{};BootPoseValue p{};Clock c{t,0};
    seed(s,t);assert(b.reset(1)&&b.begin(1,1)&&b.prepare(1,1,tok)&&makeBootPoseValue(s,1,t,p));
    assert(b.boot(1,tok,s,p,t-2000000,t+30000,t,t,0,c));
    assert(b.checkout(s,tok));if(d)(void)s.accel(t+d,a);
    assert(makeBootPoseValue(s,1,t+d,p));c.now=t+d+lag;
    const bool want=lag+tail<=5000&&d+lag+tail<=20000;
    const unsigned before=c.calls;
    const bool got=b.normal(tok,s,p,c,tail);assert(got==want&&c.calls==before+1);
    AsyncTilt after;BootStateStamp stamp{};assert(b.checkout(after,stamp));
    assert(stamp.revision==tok.revision+unsigned(want));
    AsyncPoseState snap{};assert(after.snapshot(want?t+d:t,snap));assert(snap.stateUs==(want?t+d:t));
    if(got)++ok;
    else if(lag<=5000&&d+lag<=20000)++tailOnly;
    else ++stale;
    Box boot;assert(boot.reset(1)&&boot.begin(1,1)&&boot.prepare(1,1,tok));
    const bool bw=want&&lag+tail<=2000;
    assert(boot.boot(1,tok,s,p,t-2000000,t+d+2000,t+d,t+d,tail,c)==bw);
    assert(!boot.prepare(1,1,tok));if(bw)++bootOk;
    ++cases;
  }
  AsyncTilt s;BootPoseValue p{};seed(s,t);assert(makeBootPoseValue(s,1,t,p));
  using Policy=BootPoseCommitPolicy<5000,20000>;
  auto bad=p;bad.q.x=1;assert(!Policy::accept(s,bad,t,0));
  bad=p;--bad.gyroUs;assert(!Policy::accept(s,bad,t,0));
  bad=p;--bad.sampleUs;--bad.gyroUs;assert(!Policy::accept(s,bad,t,0));
  assert(!Policy::accept(s,p,t-1,0));
  const auto max=std::numeric_limits<uint64_t>::max();seed(s,max-10);assert(makeBootPoseValue(s,1,max-10,p));
  assert(Policy::accept(s,p,max-1,1)&&!Policy::accept(s,p,max-1,2));
  std::printf("cases=%u normal_ok=%u stale=%u tail_only=%u boot_ok=%u box=%zu legacy=%zu\n",cases,ok,stale,tailOnly,bootOk,sizeof(Box),sizeof(BootAtomicState<AsyncTilt,BootPoseValue,std::mutex>));
}
