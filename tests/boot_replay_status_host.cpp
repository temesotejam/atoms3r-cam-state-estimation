#include "boot_event_ring.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
using R=BootReplayStatus;
static bool same(const AsyncTilt& a,const AsyncTilt& b,uint64_t t){
  AsyncPoseState x{},y{}; const bool u=a.snapshot(t,x),v=b.snapshot(t,y);
  uint64_t p=0,q=0; const bool ap=a.lastAccelUs(p),bp=b.lastAccelUs(q);
  return u==v&&ap==bp&&(!ap||p==q)&&a.corrections()==b.corrections()&&
    (!u||(x.stateUs==y.stateUs&&x.gyroUs==y.gyroUs&&x.q.w==y.q.w&&x.q.x==y.q.x&&x.q.y==y.q.y&&x.q.z==y.q.z));
}
static unsigned counts[7]={};
template<size_t N> static void sweep(){
  const uint64_t base=100000;
  for(unsigned n=1;n<=12;++n)for(unsigned at=1;at<=n;++at)
  for(unsigned fault=0;fault<4;++fault)for(unsigned token=0;token<4;++token)
  for(int lag:{-1,0,20000,20001}){
    AsyncTilt seed;assert(seed.reset({1,0,0,0},{0,0,0}));assert(seed.gyro(base,{0.1f,0,0}));
    seed.accel(base,{0,0,1}); AsyncTilt ref=seed;
    BootEventRing<N> ring(7,0);uint64_t seq=0;
    for(unsigned i=1;i<=n;++i){
      const uint64_t t=base+1000*i; const Vec3 w={0.2f*i,0.1f,0.3f};
      const Vec3 bad={std::numeric_limits<float>::quiet_NaN(),0,0};
      assert(ring.push({7,seq++},{t,true,fault==1&&i==at?bad:w}));
      if(fault==2&&i==at)assert(ring.push({7,seq++},{t,true,w}));
      assert(ref.gyro(t,w));
    }
    if(fault==3)ring.gap(7);
    BootCursor start={token==1?6u:7u,token==3?seq+1:0};
    BootCursor end={7,token==2?seq-1:seq};
    const uint64_t last=base+1000*n,now=last+lag;
    const R expected=token==1?R::wrong_epoch:token?R::cursor_mismatch:
      fault==3||seq>N?R::history_lost:lag<0?R::future_event:
      fault?R::invalid_event:lag>20000?R::final_unavailable:R::ok;
    AsyncTilt a=seed,b=seed;
    const R r=ring.replayCheckedStatus(start,end,a,now);
    assert(r==expected); ++counts[static_cast<unsigned>(r)];
    assert(ring.replayChecked(start,end,b,now)==(r==R::ok));
    assert(r==R::ok?same(a,ref,now)&&same(b,ref,now):same(a,seed,base)&&same(b,seed,base));
  }
}
int main(){
  sweep<4>();sweep<8>();sweep<16>();
  // Stale at read time is not proof of a broken gyro interval: delayed ingress
  // may supply a sample within the previous 20ms integration limit.
  AsyncTilt seed;assert(seed.reset({1,0,0,0},{0,0,0}));assert(seed.gyro(100000,{0.1f,0,0}));
  BootEventRing<4> r(1,0);assert(r.push({1,0},{101000,true,{0.2f,0,0}}));
  AsyncTilt a=seed;assert(r.replayCheckedStatus({1,0},{1,1},a,122000)==R::final_unavailable);
  assert(same(a,seed,100000));assert(r.push({1,1},{116000,true,{0.3f,0,0}}));
  assert(r.replayCheckedStatus({1,0},{1,2},a,122000)==R::ok);
  AsyncTilt ref=seed;assert(ref.gyro(101000,{0.2f,0,0}));assert(ref.gyro(116000,{0.3f,0,0}));assert(same(a,ref,122000));
  // A real interval beyond the integration limit is not rescued by a fresh final sample.
  BootEventRing<4> late(2,0);assert(late.push({2,0},{121001,true,{0,0,0}}));
  a=seed;assert(late.replayCheckedStatus({2,0},{2,1},a,121001)==R::invalid_event);assert(same(a,seed,100000));
  unsigned total=0;for(unsigned n:counts)total+=n;
  std::printf("cases=%u ok=%u wrong_epoch=%u cursor_mismatch=%u history_lost=%u future_event=%u invalid_event=%u final_unavailable=%u ring8=%zu\n",total,counts[0],counts[1],counts[2],counts[3],counts[4],counts[5],counts[6],sizeof(BootEventRing<8>));
}
