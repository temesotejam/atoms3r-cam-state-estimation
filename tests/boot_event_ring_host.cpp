#include "boot_event_ring.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace ase;
static const uint64_t base=1000000;
static unsigned queries=0,accepted=0,rejected=0;
static AsyncTilt seed(){AsyncTilt f;assert(f.reset({1,0,0,0},{.01f,-.02f,.03f}));assert(f.gyro(base,{.3f,-.2f,.1f}));return f;}
static bool feed(AsyncTilt& f,const BootEvent& e){return e.gyro?f.gyro(e.t,e.v):f.accel(e.t,e.v);}
static void same(const AsyncTilt& a,const AsyncTilt& b,uint64_t now){
  AsyncPoseState x,y;assert(a.snapshot(now,x)&&b.snapshot(now,y));
  assert(x.stateUs==y.stateUs&&x.gyroUs==y.gyroUs&&a.corrections()==b.corrections());
  assert(x.q.w==y.q.w&&x.q.x==y.q.x&&x.q.y==y.q.y&&x.q.z==y.q.z);
}
template<size_t N> static void sweep(){
  const uint64_t max=std::numeric_limits<uint64_t>::max();
  for(uint64_t first:{uint64_t(1),uint64_t(100),max-130})
  for(size_t count=0;count<=2*N+2;++count){
    BootEventRing<N> r(7,first);std::vector<AsyncTilt> states{seed()};
    for(size_t i=0;i<count;++i){
      BootEvent e={base+100*(1+i/2),i%2==0,i%2==0?Vec3{.4f,.1f,-.2f}:(i%4==1?Vec3{0,0,1.4f}:Vec3{.6f,0,.8f})};
      assert(r.push({7,first+i},e));auto f=states.back();feed(f,e);states.push_back(f);
    }
    const uint64_t now=base+100*(1+count/2);
    for(size_t s=0;s<=count+1;++s)for(int d=-1;d<=1;++d){
      ++queries;auto candidate=s<=count?states[s]:seed();const auto before=candidate;
      // Avoid wrapping the independent watermark in the test itself.
      const uint64_t end=d<0?first+count-1:d>0?(first+count==max?0:first+count+1):first+count;
      const bool valid=d==0&&s<=count&&(count<=N||s>=count-N);
      const uint64_t start=s>max-first?0:first+s;
      const bool got=r.replay({7,start},{7,end},candidate,now);
      assert(got==valid);if(got){++accepted;same(candidate,states.back(),now);}else{++rejected;same(candidate,before,now);}
    }
    auto f=seed();assert(!r.replay({6,first},r.cursor(),f,now));
  }
}
int main(){
  sweep<1>();sweep<2>();sweep<4>();sweep<8>();sweep<16>();sweep<32>();sweep<64>();
  const BootEvent e={base+1000,true,{.1f,.2f,.3f}};
  for(unsigned mode=0;mode<6;++mode){
    BootEventRing<2> r(7,1);auto f=seed(),before=f;assert(r.push({7,1},e));
    if(mode==0){assert(!r.push({6,2},e));assert(r.replay({7,1},r.cursor(),f,e.t));continue;}
    if(mode==1)assert(!r.push({7,3},e)); // missing
    if(mode==2)assert(!r.push({7,1},e)); // duplicate
    if(mode==3)assert(!r.push({7,2},{base,true,e.v})); // reverse
    if(mode==4)r.gap(7); // ingress loss before sequencing
    if(mode==5){r.gap(6);assert(!r.replay({7,1},r.cursor(),f,base));same(f,before,base);continue;}
    assert(!r.replay({7,1},r.cursor(),f,e.t));same(f,before,e.t);
  }
  BootEventRing<2> overflow(7,std::numeric_limits<uint64_t>::max());assert(!overflow.push(overflow.cursor(),e));
  BootEventRing<2> late(7,1);auto f=seed(),before=f;
  assert(late.push({7,1},{base+20001,true,e.v}));assert(!late.replay({7,1},late.cursor(),f,base+20001));same(f,before,base);
  std::printf("queries=%u accepted=%u rejected=%u event=%zu cursor=%zu ring32=%zu ring64=%zu candidate=%zu\n",queries,accepted,rejected,sizeof(BootEvent),sizeof(BootCursor),sizeof(BootEventRing<32>),sizeof(BootEventRing<64>),sizeof(AsyncTilt));
}
