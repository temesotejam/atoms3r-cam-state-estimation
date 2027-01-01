#include "boot_permit.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
static const Vec3 w={0,0,0.008726646f},a={0.5f,0,0.8660254f};
struct Clock { uint64_t entry,late; unsigned calls; uint64_t operator()(){return calls++?late:entry;} };
static uint64_t collect(BootPermit& p,BootKey k,uint64_t start){
  for(unsigned ms=0;ms<=2000;ms+=5){
    auto e=p.feed(k,start+ms*1000,true,w,ms%10==0,a);
    assert(e==(ms==2000?BootPermit::Event::pending:BootPermit::Event::collecting));
  }
  return start+2000000;
}
int main(){
  unsigned cases=0,ok=0,lateReject=0,reverseReject=0;
  const uint64_t start=1000000;const BootKey k={2,7},old={2,6},next={2,8};
  for(uint64_t margin:{0u,20u,100u,20000u,100000u})
  for(int e:{-1,0,1,10,20,100,19980,20000,20001})
  for(int prep:{-1,0,1,20,100,1000})
  for(uint64_t tail:{0u,20u,100u}){
    ++cases;BootPermit p(2);AsyncTilt live;BootKey origin={1,99};
    assert(live.reset({1,0,0,0},{0,0,0})&&live.gyro(start,w));
    assert(p.begin({k,start,start+2000000+margin},start));
    const uint64_t ready=collect(p,k,start),end=ready+margin;
    Clock c={ready+e,ready+e+prep,0};
    const uint64_t deadline=end<ready+20000?end:ready+20000;
    const bool entryOk=c.entry>=ready&&c.entry+tail<=deadline;
    const bool expected=entryOk&&c.late>=c.entry&&c.late+tail<=deadline;
    assert(!p.applyTimed(old,c,tail,live,origin)&&c.calls==0);
    assert(!p.expire(old,deadline+1));
    const bool accepted=p.applyTimed(k,c,tail,live,origin);
    assert(accepted==expected&&c.calls==(entryOk?2u:1u));
    if(accepted){++ok;AsyncPoseState s;assert(live.snapshot(c.late+tail,s)&&s.stateUs==ready&&origin.seq==7);}
    else {assert(live.q().w==1&&origin.epoch==1&&origin.seq==99);if(entryOk){++lateReject;if(prep<0)++reverseReject;}}
    assert(!p.applyTimed(k,c,tail,live,origin));
    assert(!p.begin({k,deadline,deadline+3000000},deadline));
    assert(p.begin({next,deadline,deadline+3000000},deadline));
    assert(!p.expire(k,deadline+4000000));assert(p.cancel(next));
  }
  unsigned expiry=0;
  for(bool pending:{false,true})for(int offset:{-1,0,1}){
    BootPermit p(2);assert(p.begin({k,start,start+3000000},start));
    uint64_t deadline=start+3000000;if(pending)deadline=collect(p,k,start)+20000;
    assert(!p.expire(old,deadline+1));assert(p.expire(k,deadline+offset)==(offset>0));
    if(offset>0){assert(!p.begin({k,deadline,deadline+3000000},deadline));assert(p.begin({next,deadline,deadline+3000000},deadline));}
    else assert(p.cancel(k));
    ++expiry;
  }
  std::printf("cases=%u accepted=%u late_reject=%u reverse_reject=%u expiry=%u sizeof_permit=%zu sizeof_async=%zu\n",cases,ok,lateReject,reverseReject,expiry,sizeof(BootPermit),sizeof(AsyncTilt));
}
