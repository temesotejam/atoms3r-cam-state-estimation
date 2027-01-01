#include "boot_permit.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
using E=BootPermit::Event;
static const Vec3 w={0,0,0.008726646f},a={0.5f,0,0.8660254f};
static uint64_t collect(BootPermit& p,BootKey k,uint64_t start,unsigned phase){
  for(unsigned ms=0;ms<=2020;++ms){
    E e=p.feed(k,start+ms*1000,ms%5==0,w,ms>=phase&&(ms-phase)%10==0,a);
    if(e==E::pending)return start+ms*1000;
    if(e==E::rejected)return 0;
    assert(e==E::collecting);
  }
  assert(false);return 0;
}
int main(){
  unsigned cases=0,accepted=0,stale=0,denied=0;
  const uint64_t start=1000000;
  for(unsigned phase=0;phase<10;++phase)for(unsigned endMs:{2000u,2010u,2020u,3000u})
  for(int delay:{-1,0,1,10000,20000,20001})for(unsigned action=0;action<5;++action){
    ++cases;BootPermit p(2);BootKey k={2,7},old={2,6};
    AsyncTilt live;assert(live.reset({1,0,0,0},{0,0,0})&&live.gyro(start,w));
    BootKey origin={1,99};
    assert(p.begin({k,start,start+endMs*1000},start));
    assert(!p.begin({k,start,start+3000000},start));
    uint64_t ready=collect(p,k,start,phase);
    if(action==1)assert(p.cancel(k)==(ready!=0));
    if(action==2)assert(p.resetEpoch(3));
    if(action==3){assert(!p.cancel(old));assert(!p.apply(old,start+2000000,live,origin));++stale;}
    if(action==4&&ready)assert(p.feed(k,ready+1,false,w,false,a)==E::rejected);
    uint64_t nominal=start+(phase==0?2000:phase<=5?2005:2010)*1000;
    assert(ready==(nominal<=start+endMs*1000?nominal:0));
    uint64_t now=nominal+delay;
    bool expected=ready&&(action==0||action==3)&&delay>=0&&delay<=20000&&now<=start+endMs*1000;
    bool ok=p.apply(k,now,live,origin);assert(ok==expected);
    if(ok){++accepted;AsyncPoseState s;assert(live.snapshot(now,s)&&s.stateUs==ready&&s.gyroUs==ready);assert(origin.epoch==2&&origin.seq==7);assert(std::fabs(2*(s.q.x*s.q.z-s.q.w*s.q.y)-0.5f)<1e-6f);}
    else{++denied;assert(origin.epoch==1&&origin.seq==99&&live.q().w==1);}
    assert(!p.apply(k,now,live,origin));
  }
  // Cancel then immediately start another grant: stale callbacks must not consume it.
  BootPermit p(2);BootKey akey={2,7},bkey={2,8};AsyncTilt live;BootKey origin={0,0};
  assert(p.begin({akey,start,start+3000000},start));assert(p.cancel(akey));
  assert(!p.begin({akey,start,start+3000000},start+1));
  assert(p.begin({bkey,start,start+3000000},start+1));
  assert(!p.cancel(akey)&&!p.apply(akey,start+1,live,origin));
  assert(p.feed(akey,start+1,true,w,true,a)==E::ignored);
  uint64_t ready=collect(p,bkey,start+1,0);assert(ready&&p.apply(bkey,ready,live,origin));
  assert(origin.seq==8);assert(!p.resetEpoch(2));
  std::printf("cases=%u accepted=%u denied=%u stale_probes=%u sizeof_permit=%zu sizeof_rest=%zu sizeof_async=%zu\n",cases,accepted,denied,stale,sizeof(BootPermit),sizeof(RestWindow),sizeof(AsyncTilt));
}
