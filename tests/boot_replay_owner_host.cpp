#include "boot_replay_owner.hpp"
#include <cassert>
#include <cstdio>
using namespace ase;
static const Vec3 w={0,0,0.008726646f},a={0.5f,0,0.8660254f},moving={0.1f,0.2f,0.3f};
static const uint64_t start=1000000,ready=3000000;
static const BootKey key={7,1},old={7,0},next={7,2};
struct Clock {uint64_t first,last; unsigned calls; uint64_t operator()(){return calls++?last:first;}};
static bool eq(Quat x,Quat y){return x.w==y.w&&x.x==y.x&&x.y==y.y&&x.z==y.z;}
static unsigned cases=0,accepted=0,rejected=0;
template<size_t N> static void run(){
  for(unsigned n=0;n<=36;++n)for(unsigned same=0;same<2;++same)for(unsigned fault=0;fault<7;++fault){
    BootReplayOwner<N> owner(7); BootPermit ref(7); AsyncTilt expected,live; BootKey provenance={3,9},tmp{};
    const BootGrant grant={key,start,ready+20000};
    assert(owner.begin(grant,start)&&ref.begin(grant,start));
    for(unsigned ms=0;ms<=2000;ms+=5){const auto t=start+ms*1000;
      assert(owner.feed(t,true,w,ms%10==0,a));
      ref.feed(key,t,true,w,ms%10==0,a);
    }
    assert(owner.pending()&&ref.apply(key,ready,expected,tmp));
    assert(live.reset({1,0,0,0},{0,0,0})&&live.gyro(ready,w));
    assert(!owner.cancel(old));
    uint64_t end=ready;
    for(unsigned i=0;i<n;++i){
      bool gyro=(i%2==0);end=ready+(same?(i/2)*400+400*(gyro?0:1):i*400+400);
      // Same-time first gyro is a rejected duplicate; the next accel still replays.
      assert(owner.feed(end,gyro,moving,!gyro,a));
      if(gyro)expected.gyro(end,moving);else expected.accel(end,a);
    }
    if(fault==1)owner.gap();
    if(fault==2)assert(owner.cancel(key));
    if(fault==3)assert(owner.expire(key,ready+20001));
    const uint64_t entry=fault==4?ready+20001:end;
    const uint64_t late=fault==5?entry-1:entry;
    const uint64_t mark=fault==6?end+1:ready;
    Clock c={entry,late,0};
    assert(!owner.publish(old,c,20,true,ready,live,provenance)&&c.calls==0);
    const bool ok=owner.publish(key,c,20,true,mark,live,provenance);
    const bool want=fault==0&&n<=N;
    assert(ok==want);++cases;
    if(ok){++accepted;AsyncPoseState s,t;assert(live.snapshot(late,s)&&expected.snapshot(late,t));
      assert(eq(s.q,t.q)&&s.stateUs==t.stateUs&&s.gyroUs==t.gyroUs&&live.corrections()==expected.corrections());
      assert(provenance.epoch==7&&provenance.seq==1);
    }else{++rejected;assert(eq(live.q(),{1,0,0,0})&&provenance.epoch==3&&provenance.seq==9);AsyncPoseState s;assert(live.snapshot(ready,s)&&s.stateUs==ready);}
    assert(!owner.publish(key,c,0,false,0,live,provenance));
    assert(!owner.begin({key,end,end+3000000},end));
    assert(owner.begin({next,end,end+3000000},end));
    assert(!owner.expire(key,end+4000000)&&owner.cancel(next));
  }
}
int main(){run<4>();run<8>();run<16>();run<32>();
  BootReplayOwner<4> near(7,std::numeric_limits<uint64_t>::max()-1);
  assert(!near.feed(start,true,w,true,a));
  assert(near.feed(start,true,w,false,a));
  assert(!near.feed(start+1,true,w,false,a));
  assert(!near.begin({key,start,start+3000000},start));
  std::printf("cases=%u accepted=%u rejected=%u owner32=%zu owner64=%zu permit=%zu ring32=%zu async=%zu\n",cases,accepted,rejected,sizeof(BootReplayOwner<32>),sizeof(BootReplayOwner<64>),sizeof(BootPermit),sizeof(BootEventRing<32>),sizeof(AsyncTilt));
}
