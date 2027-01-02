#include "boot_atomic_state.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
#include <atomic>
#include <algorithm>
using namespace ase;
struct State {uint64_t id; uint64_t padding[12];};
struct Value {uint64_t epoch,sampleUs,id,quality;float q[4];bool valid()const{return id!=0;}};
using Box=BootAtomicState<State,Value,std::mutex>;
static State state(uint64_t id){State s{};s.id=id;return s;}
static Value value(uint64_t e,uint64_t t,uint64_t id){return {e,t,id,id+1,{float(id),2,3,4}};}
struct Clock {uint64_t now;uint64_t operator()(){return now;}};
static bool boot(Box& b,uint64_t k,BootStateStamp t,uint64_t id,uint64_t stamp,Clock& c,uint64_t end=3020000){
  return b.boot(k,t,state(id),value(t.epoch,stamp,id),1000000,end,3000000,3000000,20,c);}
static void seed(Box& b){Clock c{3000000};BootStateStamp t{};assert(b.reset(7)&&b.begin(7,1)&&b.prepare(7,1,t)&&boot(b,1,t,1,3000000,c));}
int main(){unsigned cases=0,yes=0,no=0;
  for(unsigned fault=0;fault<7;++fault)for(unsigned wait=0;wait<8;++wait)
  for(unsigned sample=0;sample<4;++sample)for(unsigned remaining=0;remaining<6;++remaining){
    Box b;seed(b);BootStateStamp t{},n{};State s{};Clock c{3000100};
    assert(b.begin(7,2)&&b.prepare(7,2,t)&&b.checkout(s,n)&&s.id==1);
    if(fault==1)assert(b.normal(n,state(3),value(7,3000000,3),c));
    if(fault==2)assert(b.gap(7));
    if(fault==3)assert(b.cancel(7,2));
    if(fault==4)assert(b.reset(8));
    if(fault==5){uint64_t gen=0;assert(b.gap(7)&&b.observe(7,gen)&&b.acknowledge(7,gen));}
    if(fault==6)assert(b.gap(7)&&b.gap(7)&&!b.acknowledge(7,1));
    c.now=3000100+wait*10;
    uint64_t stamp=sample==0?2999999:sample==1?3000000:sample==2?3000100:3001000;
    const uint64_t end=3000100+remaining*20;
    const bool want=fault==0&&stamp>=3000000&&stamp<=c.now&&c.now+20<=end;
    const bool ok=boot(b,2,t,2,stamp,c,end);assert(ok==want);++cases;ok?++yes:++no;
    Value v{};bool got=b.read(7,1000,c,v);assert(got==(fault==0||fault==1||fault==3));
    if(got){const unsigned id=ok?2:fault==1?3:1;assert(v.id==id&&b.checkout(s,n)&&s.id==id);}
    else assert(!b.checkout(s,n)&&!v.valid());
    assert(!boot(b,2,t,2,stamp,c,end));
  }
  Box b;seed(b);Clock c{3000100};State s{};BootStateStamp old{},fresh{};Value v{};uint64_t gen=0;
  assert(b.checkout(s,old)&&b.gap(7)&&b.observe(7,gen)&&b.acknowledge(7,gen));
  assert(!b.normal(old,state(9),value(7,3000100,9),c)&&!b.read(7,1000,c,v)&&!b.checkout(s,fresh));
  assert(b.begin(7,2)&&b.prepare(7,2,fresh));assert(!boot(b,2,fresh,2,2999999,c));
  assert(b.begin(7,3)&&b.prepare(7,3,fresh)&&boot(b,3,fresh,3,3000100,c));
  assert(b.read(7,1000,c,v)&&v.id==3&&b.checkout(s,fresh)&&s.id==3);
  BootStateStamp cancelled{},current{};assert(b.begin(7,4)&&b.prepare(7,4,cancelled)&&b.cancel(7,4));
  assert(b.begin(7,5)&&b.prepare(7,5,current));
  assert(!boot(b,5,cancelled,4,3000100,c)&&!b.normal(current,state(4),value(7,3000100,4),c));
  assert(boot(b,5,current,5,3000100,c));
  // Race a normal candidate with a detected gap. After join neither order
  // may leave a valid published snapshot or permit stale normal recovery.
  unsigned races=0;
  for(unsigned i=0;i<500;++i){Box q;seed(q);BootStateStamp t{};State x{};assert(q.checkout(x,t));
    std::atomic<bool> go{false};std::thread a([&]{while(!go.load()){}Clock local{3000100};q.normal(t,state(2),value(7,3000100,2),local);});
    std::thread d([&]{while(!go.load()){}assert(q.gap(7));});go=true;a.join();d.join();
    assert(!q.read(7,1000,c,v)&&!q.checkout(x,t));++races;
  }
  std::printf("cases=%u yes=%u no=%u races=%u state=%zu value=%zu stamp=%zu box=%zu mutex=%zu\n",cases,yes,no,races,sizeof(State),sizeof(Value),sizeof(BootStateStamp),sizeof(Box),sizeof(std::mutex));
}
