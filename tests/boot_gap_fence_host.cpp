#include "boot_gap_fence.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <iostream>
#include <mutex>
#include <thread>
using namespace ase;
using Gate=BootGapFence<std::mutex>;
int main(){
  unsigned cases=0,accepted=0;
  // Exhaustive serial orders of current gap/cancel/commit and stale gap/cancel/reset.
  std::array<int,6> p={{0,1,2,3,4,5}};
  for(unsigned mask=0;mask<8;++mask){
    p={{0,1,2,3,4,5}};
    do {
      Gate f;GapFenceToken t;assert(f.reset(2)&&f.begin(2,7,t));
      bool invalid=false,reset=false;unsigned writes=0;
      for(int e:p){
        if(e==0 && (mask&1)){assert(f.gap(2)==!reset);invalid=true;}
        if(e==1 && (mask&2)){f.cancel(2,7);invalid=true;}
        if(e==2){bool ok=f.commit(t,[&]() noexcept {++writes;return true;});assert(ok==!invalid);accepted+=ok;}
        if(e==3){assert(!f.gap(1));}
        if(e==4){assert(!f.cancel(2,6));}
        if(e==5 && (mask&4)){assert(f.reset(3));invalid=true;reset=true;}
      }
      assert(writes<=1);assert(!f.commit(t,[&]() noexcept {++writes;return true;}));++cases;
    }while(std::next_permutation(p.begin(),p.end()));
  }
  // Late ACK, same key reuse, failed callback, and generation saturation.
  Gate f;GapFenceToken t;uint64_t g=0;assert(f.reset(1)&&f.begin(1,1,t));
  assert(f.gap(1)&&f.observe(1,g)&&g==1&&f.gap(1));
  assert(!f.acknowledge(1,g)&&!f.begin(1,2,t));
  assert(f.observe(1,g)&&g==2&&f.acknowledge(1,g));
  assert(!f.begin(1,1,t)&&f.begin(1,2,t));
  assert(!f.commit(t,[]() noexcept {return false;}));
  assert(!f.commit(t,[]() noexcept {return true;}));
  BootGapFence<std::mutex,uint8_t> small;assert(small.reset(1));
  for(unsigned i=1;i<=255;++i){assert(small.gap(1)&&small.observe(1,g)&&g==i);assert(small.acknowledge(1,g)==(i<255));}
  assert(small.gap(1)&&small.observe(1,g)&&g==255&&!small.begin(1,1,t));
  assert(small.reset(2)&&small.begin(2,1,t));
  // Real two-thread race: after join, old token is unusable and ACK is required.
  unsigned races=0,raceAccepted=0;
  for(unsigned i=0;i<1000;++i){Gate x;GapFenceToken v;assert(x.reset(1)&&x.begin(1,1,v));bool ok=false;unsigned writes=0;
    std::thread a([&]{assert(x.gap(1));});
    std::thread b([&]{ok=x.commit(v,[&]() noexcept {++writes;return true;});});
    a.join();b.join();assert(writes==unsigned(ok));assert(!x.commit(v,[]() noexcept {return true;}));
    assert(!x.begin(1,2,v)&&x.observe(1,g)&&x.acknowledge(1,g)&&x.begin(1,2,v));++races;raceAccepted+=ok;
  }
  std::cout<<"orders="<<cases<<" accepted="<<accepted<<" races="<<races<<" raceAccepted="<<raceAccepted<<" gateBytes="<<sizeof(Gate)<<" mutexBytes="<<sizeof(std::mutex)<<" tokenBytes="<<sizeof(GapFenceToken)<<"\n";
}
