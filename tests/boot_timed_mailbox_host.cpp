#include "boot_timed_mailbox.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
#include <atomic>
#include <initializer_list>
using namespace ase;
struct Value {
  uint64_t epoch,sampleUs,origin,quality;
  float q[4];
  bool valid() const {return origin!=0;}
};
static Value value(uint64_t e,uint64_t t,uint64_t o){return {e,t,o,o+1,{float(o),2,3,4}};}
struct FakeLock {
  static bool held;
  void lock(){assert(!held);held=true;}
  void unlock(){assert(held);held=false;}
};
bool FakeLock::held=false;
struct Clock {uint64_t now;bool inside;uint64_t operator()(){assert(FakeLock::held==inside);return now;}};
int main(){
  unsigned cases=0,yes=0,no=0;
  const uint64_t start=1000000,ready=3000000,entry=ready+100;
  for(uint64_t remaining: {0,1,5,10,20,50,100})
  for(uint64_t wait: {0,1,5,10,20,50,100,200})
  for(uint64_t tail: {0,1,5,10,20})
  for(uint64_t epoch: {6,7,8})
  for(uint64_t stamp: {ready-1,ready,ready+1,entry+201})
  for(bool invalid: {false,true}){
    BootTimedMailbox<Value,FakeLock> box;
    assert(box.reset(7)&&box.publish(value(7,ready,1)));
    if(invalid)assert(box.invalidate(7));
    Clock c{entry+wait,true};
    bool ok=box.publishTimed(value(epoch,stamp,2),start,entry+remaining,ready,entry,tail,c);
    bool expected=epoch==7&&stamp>=ready&&stamp<=entry+wait&&wait+tail<=remaining;
    assert(ok==expected);++cases;ok?++yes:++no;
    Clock read{entry+200,false};Value out{};
    bool got=box.read(read,1000,7,out);
    assert(got==(ok||!invalid));
    assert(out.origin==(ok?2u:invalid?0u:1u));
    assert(!box.publish(value(7,ready-1,3)));
    assert(box.reset(8)&&!box.reset(7)&&!box.invalidate(7));
    assert(!box.publish(value(7,entry+300,3))&&box.publish(value(8,1,3)));
  }
  BootTimedMailbox<Value,FakeLock> edge;assert(edge.reset(7));
  Clock backwards{entry-1,true};
  assert(!edge.publishTimed(value(7,ready,2),start,entry+100,ready,entry,0,backwards));
  const uint64_t max=~uint64_t(0);Clock near{max-1,true};
  assert(!edge.publishTimed(value(7,max-1,2),max-10,max,max-10,max-2,2,near));
  assert(edge.publishTimed(value(7,max-1,2),max-10,max,max-10,max-2,1,near));
  Clock stale{max,false};Value out{};assert(!edge.read(stale,1,8,out)&&!out.valid());
  BootTimedMailbox<Value,std::mutex> shared;assert(shared.reset(1));
  std::atomic<bool> go{false};std::atomic<unsigned> reads{0};
  auto reader=[&]{while(!go.load()){} auto clock=[](){return uint64_t(100000);};
    for(unsigned i=0;i<100000;++i){Value v{};if(shared.read(clock,100000,0,v)){
      assert(v.epoch==1&&v.sampleUs==v.origin&&v.quality==v.origin+1&&v.q[0]==float(v.origin));++reads;
    }}};
  assert(shared.publish(value(1,1,1)));std::thread a(reader),b(reader);go=true;
  for(uint64_t i=2;i<=50000;++i){assert(shared.publish(value(1,i,i)));if(i%31==0)assert(shared.invalidate(1));}
  a.join();b.join();assert(reads>0);
  std::printf("cases=%u accepted=%u rejected=%u concurrent_reads=%u value=%zu mailbox=%zu mutex=%zu\n",cases,yes,no,reads.load(),sizeof(Value),sizeof(shared),sizeof(std::mutex));
}
