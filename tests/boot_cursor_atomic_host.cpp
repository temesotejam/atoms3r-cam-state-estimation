#include "boot_cursor_atomic.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
using namespace ase;
using Box=BootCursorAtomic<std::mutex>;
struct Clock {uint64_t now; uint64_t operator()(){return now;}};
const uint64_t t0=3000000;
const Vec3 w={0.1f,0.2f,0.3f},a={0,0,1};
static AsyncTilt init(Box& b){
  AsyncTilt s; assert(s.reset({1,0,0,0},{0,0,0})&&s.gyro(t0,w));
  BootStateStamp t{}; Clock c{t0};
  assert(b.reset(1)&&b.begin(1,1)&&b.prepare(1,1,t));
  assert(b.boot(1,t,s,{1,10},t0-2000000,t0+20000,t0,t0,0,c));return s;
}
static void same(const AsyncTilt& a,const AsyncTilt& b,uint64_t now){
  AsyncPoseState x{},y{};assert(a.snapshot(now,x)&&b.snapshot(now,y));
  assert(x.stateUs==y.stateUs&&x.gyroUs==y.gyroUs&&a.corrections()==b.corrections());
  assert(x.q.w==y.q.w&&x.q.x==y.q.x&&x.q.y==y.q.y&&x.q.z==y.q.z);
}
int main(){
  unsigned cases=0,rejected=0,recovered=0;
  for(unsigned n=1;n<=8;++n)for(unsigned split=1;split<=n;++split)
  for(unsigned lag=0;lag<=6000;lag+=500)for(unsigned tail=0;tail<=1000;tail+=250){
    Box b; AsyncTilt ref=init(b),prefix=ref;BootEventRing<8> ring(1,10);
    uint64_t end=10,last=0; unsigned i=0;
    auto push=[&](){++i;last=t0+1000*i; const bool g=i%3!=0;
      assert(ring.push({1,end++},{last,g,g?w:a}));
      if(g)assert(ref.gyro(last,w));else (void)ref.accel(last,a);
    };
    while(i<split)push();
    Clock c{last+lag}; auto r=b.advance(ring,{1,end},c,tail);
    const bool ok=lag+tail<=5000; assert((r.code==BootAdvance::ok)==ok);
    BootCursorState state{};BootStateStamp stamp{};assert(b.checkout(state,stamp));
    assert(state.next==(ok?end:10)&&stamp.revision==1+unsigned(ok));
    same(state.tilt,ok?ref:prefix,last); if(!ok)++rejected;
    while(i<n)push();
    c.now=last; r=b.advance(ring,{1,end},c);
    assert(r.code==((ok&&split==n)?BootAdvance::no_events:BootAdvance::ok));
    assert(b.checkout(state,stamp)&&state.next==end);same(state.tilt,ref,last);
    BootPoseValue v{};assert(b.read(1,c,v)&&v.q.w==ref.q().w);
    if(!ok)++recovered;
    ++cases;
  }
  Box b;init(b);BootEventRing<2> ring(1,10);Clock c{t0+3000};
  assert(ring.push({1,10},{t0+1000,true,w}));
  assert(b.advance(ring,{1,12},c).replay==BootReplayStatus::cursor_mismatch);
  assert(ring.push({1,11},{t0+2000,true,w})&&ring.push({1,12},{t0+3000,true,w}));
  assert(b.advance(ring,{1,13},c).replay==BootReplayStatus::history_lost);
  BootCursorState state{};BootStateStamp stamp{};assert(b.checkout(state,stamp)&&state.next==10);
  Box g;init(g);BootEventRing<2> r2(1,10);assert(r2.push({1,10},{t0+1000,true,w}));
  unsigned calls=0;auto gapClock=[&](){if(++calls==1)assert(g.gap(1));return t0+1000;};
  assert(g.advance(r2,{1,11},gapClock).code==BootAdvance::commit_rejected&&calls==1);
  BootPoseValue v{};assert(!g.read(1,c,v)&&!g.checkout(state,stamp));
  Box h;init(h);calls=0;auto reverse=[&](){return ++calls==1?t0+2000:t0+1000;};
  assert(h.advance(r2,{1,11},reverse).code==BootAdvance::commit_rejected);
  assert(h.checkout(state,stamp)&&state.next==10);
  std::printf("cases=%u rejected=%u recovered=%u state=%zu box=%zu legacy=%zu result=%zu\n",cases,rejected,recovered,sizeof(BootCursorState),sizeof(Box),sizeof(BootPoseAtomicState<std::mutex,5000,20000>),sizeof(BootAdvanceResult));
}
