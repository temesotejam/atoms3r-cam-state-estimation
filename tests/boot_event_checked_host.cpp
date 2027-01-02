#include "boot_event_ring.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace ase;
static bool same(const AsyncTilt& a,const AsyncTilt& b,uint64_t t){
  AsyncPoseState x{},y{}; const bool ax=a.snapshot(t,x),by=b.snapshot(t,y);
  return ax==by&&(!ax||(x.stateUs==y.stateUs&&x.gyroUs==y.gyroUs&&x.q.w==y.q.w&&x.q.x==y.q.x&&x.q.y==y.q.y&&x.q.z==y.q.z))&&a.corrections()==b.corrections();
}
int main(){
  unsigned cases=0,clean=0,legacyBad=0,strictBad=0,accelFalse=0;
  const float nan=std::numeric_limits<float>::quiet_NaN();
  for(uint64_t dt: {1000ULL,2500ULL,5000ULL})for(unsigned n=1;n<=8;++n)
  for(unsigned fault=0;fault<6;++fault)for(unsigned at=1;at<=n;++at)
  for(unsigned mode=0;mode<3;++mode){
    ++cases; const uint64_t base=100000, end=base+n*dt;
    AsyncTilt seed; assert(seed.reset({1,0,0,0},{0,0,0}));
    assert(seed.gyro(base,{0.2f,-0.1f,0.3f}));seed.accel(base,{0,0,1});
    AsyncTilt reference=seed; BootEventRing<32> ring(1,0); uint64_t seq=0;
    for(unsigned i=1;i<=n;++i){
      const uint64_t t=base+i*dt;
      const Vec3 w={0.3f*i,0.1f,0.2f};
      auto add=[&](BootEvent e){assert(ring.push({1,seq++},e));};
      add({t,true,i==at&&fault==1?Vec3{nan,0,0}:w});
      if(i==at&&fault==2)add({t,true,{0,0,0}});
      const Vec3 a={0,0,mode==0?1.f:mode==1?1.4f:(i%2?1.f:1.4f)};
      add({t,false,i==at&&fault==3?Vec3{0,nan,1}:a});
      if(i==at&&fault==4)add({t,false,a});
      if(i==at&&fault==5)ring.gap(2); // old epoch must not poison
      assert(reference.gyro(t,w));if(!reference.accel(t,a))++accelFalse;
    }
    AsyncTilt legacy=seed,strict=seed;
    const bool l=ring.replay({1,0},{1,seq},legacy,end),s=ring.replayChecked({1,0},{1,seq},strict,end);
    const bool expected=fault==0||fault==5;
    assert(s==expected);
    if(expected){assert(l&&same(strict,reference,end)&&same(legacy,reference,end));++clean;}
    else {legacyBad+=l;strictBad+=s;assert(same(strict,seed,base));uint64_t a=0;assert(strict.lastAccelUs(a)&&a==base);}
  }
  // Boundary: a duplicate at the cut is not hidden by the seed's state.
  AsyncTilt seed;assert(seed.reset({1,0,0,0},{0,0,0}));assert(seed.gyro(1000,{0,0,0}));seed.accel(1000,{0,0,1});
  for(bool gyro:{false,true}){BootEventRing<4> ring(2,0);assert(ring.push({2,0},{1000,gyro,{0,0,1}}));
    AsyncTilt a=seed,b=seed;assert(ring.replay({2,0},{2,1},a,1000));assert(!ring.replayChecked({2,0},{2,1},b,1000));assert(same(b,seed,1000));}
  // Valid equal-time cross-stream input and first accel returning false.
  AsyncTilt empty;assert(empty.reset({1,0,0,0},{0,0,0}));BootEventRing<2> r(3,0);
  assert(r.push({3,0},{1000,true,{0,0,0}}));assert(r.push({3,1},{1000,false,{0,0,1}}));
  assert(r.replayChecked({3,0},{3,2},empty,1000));assert(empty.corrections()==0);
  std::printf("cases=%u clean=%u legacyBad=%u strictBad=%u accelFalse=%u state=%zu ring8=%zu\n",cases,clean,legacyBad,strictBad,accelFalse,sizeof(AsyncTilt),sizeof(BootEventRing<8>));
}
