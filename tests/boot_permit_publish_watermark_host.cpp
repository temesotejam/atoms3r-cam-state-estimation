#include "boot_permit.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
static constexpr uint64_t start=1000000, ready=start+2000000;
static const Vec3 w={0,0,0.008726646f}, a={0.5f,0,0.8660254f};
static const BootKey k={2,7}, previous={2,6};
struct Clock {uint64_t entry,late; unsigned calls; uint64_t operator()(){return calls++?late:entry;}};
static void setup(BootPermit& p,AsyncTilt& live,uint64_t period,uint64_t dispatch,uint64_t& last){
  assert(p.begin({k,start,ready+100000},start));
  for(unsigned ms=0;ms<=2000;ms+=5){
    auto e=p.feed(k,start+ms*1000,true,w,ms%10==0,a);
    assert(e==(ms==2000?BootPermit::Event::pending:BootPermit::Event::collecting));
  }
  assert(live.reset({1,0,0,0},{0,0,0})&&live.gyro(ready,w));
  last=ready;
  // These events go to the running estimator, NOT the pending BootPermit.
  for(uint64_t t=ready+period;t<=dispatch;t+=period){assert(live.gyro(t,w));last=t;}
  AsyncPoseState s;assert(live.snapshot(dispatch,s)&&s.stateUs==last);
}
int main(){
  unsigned total=0,accepted=0,rewind=0,guarded=0,blocked=0;
  uint64_t worst=0;
  for(uint64_t period:{1000u,2500u,5000u,10000u}){
    unsigned pa=0,pr=0,pg=0;
    for(uint64_t delay=0;delay<=20000;delay+=100)
    for(uint64_t prep:{0u,200u,1000u}){
      ++total;
      const uint64_t dispatch=ready+delay,tail=20;
      BootPermit p(2);AsyncTilt live;BootKey origin=previous;uint64_t last=0;
      setup(p,live,period,dispatch,last);
      BootPermit q=p;AsyncTilt preserved=live;BootKey other=previous;
      Clock c={dispatch,dispatch+prep,0},d=c;
      const bool ok=p.applyTimed(k,c,tail,live,origin);
      const bool expected=delay+prep+tail<=20000;
      assert(ok==expected);
      if(ok){
        ++accepted;++pa;AsyncPoseState s;
        assert(live.snapshot(c.late+tail,s)&&s.stateUs==ready&&origin.seq==7);
        if(s.stateUs<last){++rewind;++pr;if(last-s.stateUs>worst)worst=last-s.stateUs;}
      }
      // Candidate policy: within one output continuity segment, reject a
      // pending completion older than the last published state timestamp.
      // An explicit segment reset or replay is a different policy, not tested.
      bool safe=false;
      if(ready<last){assert(q.cancel(k));++blocked;}
      else safe=q.applyTimed(k,d,tail,preserved,other);
      assert(safe==(expected&&ready>=last));
      if(safe){++guarded;++pg;AsyncPoseState s;assert(preserved.snapshot(d.late+tail,s)&&s.stateUs>=last&&other.seq==7);}
      else {AsyncPoseState s;assert(preserved.snapshot(dispatch,s)&&s.stateUs==last&&other.seq==6);}
      assert(!q.begin({k,dispatch,dispatch+3000000},dispatch));
    }
    std::printf("period_us=%llu accepted=%u rewind=%u guarded=%u\n",(unsigned long long)period,pa,pr,pg);
  }
  assert(accepted==rewind+guarded);
  std::printf("total=%u accepted=%u rewind=%u guarded=%u blocked=%u worst_us=%llu\n",total,accepted,rewind,guarded,blocked,(unsigned long long)worst);
}
