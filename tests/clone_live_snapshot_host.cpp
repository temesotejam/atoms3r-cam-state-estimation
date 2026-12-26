#include "clone_live_output.hpp"
#include "clone_live_snapshot.hpp"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
#include <type_traits>
#include <limits>
using namespace ase;
using R=CloneLiveReadStatus;
using Mail=CloneLiveSnapshotMailbox<CloneLiveOutput,std::mutex>;
static_assert(std::is_trivially_copyable<CloneLiveOutput>::value,"snapshot must be a value");
static CloneLiveOutput make(uint64_t i){
    CloneLiveOutput v{};
    v.epoch=1+i/1000;v.revision=i;v.anchorUs=10000+i;v.sampleUs=v.anchorUs+5;
    v.ageUs=1;v.q={1,0,0,0};if(i%2)v.q={0,1,0,0};
    v.status=CloneLiveStatus::ok;return v;
}
static void check(const CloneLiveOutput& v){
    const auto expected=make(v.revision);
    assert(v.valid()&&v.epoch==expected.epoch&&v.anchorUs==expected.anchorUs&&v.sampleUs==expected.sampleUs);
    assert(v.q.w==expected.q.w&&v.q.x==expected.q.x&&v.q.y==0&&v.q.z==0);
}
static void reject(const CloneLiveRead<CloneLiveOutput>& r,R s){
    assert(!r.valid()&&r.status==s&&!r.value.valid()&&!r.value.epoch&&!r.value.sampleUs);
    assert(r.value.q.w==0&&r.value.q.x==0&&r.value.q.y==0&&r.value.q.z==0);
}
int main(){
    Mail m;auto clock=[](){return uint64_t(10005);};
    reject(m.read(clock,1),R::invalid);
    m.publish(make(0));
    assert(m.read(clock,1,1).valid());
    reject(m.read(clock,1,2),R::epoch);
    reject(m.read(clock,0),R::time);
    reject(m.read([](){return uint64_t(10004);},1),R::time);
    assert(m.read([](){return uint64_t(10015);},10).value.ageUs==10);
    reject(m.read([](){return uint64_t(10016);},10),R::stale);
    auto high=make(0);high.sampleUs=std::numeric_limits<uint64_t>::max()-1;
    m.publish(high);assert(m.read([](){return std::numeric_limits<uint64_t>::max();},1).valid());
    m.publish(CloneLiveOutput{});reject(m.read(clock,1),R::invalid);
    // A reentrant publication by the clock would deadlock if called in lock.
    m.publish(make(0));auto old=m.read([&](){m.publish(make(1000));return uint64_t(10006);},2,1);
    assert(old.valid()&&old.value.epoch==1&&old.value.ageUs==1);
    reject(m.read([](){return uint64_t(11005);},2,1),R::epoch);
    // Fixed reader iterations, actual concurrent publication/read. Each valid
    // record must be one complete published generation, not a mixed record.
    m.publish(make(0));std::atomic<bool> start(false);std::atomic<unsigned> good(0),bad(0);
    auto reader=[&](){while(!start.load())std::this_thread::yield();
        for(unsigned k=0;k<100000;++k){auto r=m.read([](){return uint64_t(200000);},200000);
            if(r.valid()){check(r.value);assert(r.value.ageUs==200000-r.value.sampleUs);++good;}
            else{reject(r,R::invalid);++bad;}
        }
    };
    std::thread a(reader),b(reader),c(reader);
    std::thread writer([&](){while(!start.load())std::this_thread::yield();
        for(uint64_t i=1;i<=100000;++i){if(i%7==0)m.publish(CloneLiveOutput{});else m.publish(make(i));}
    });
    start.store(true);writer.join();a.join();b.join();c.join();
    assert(good+bad==300000&&good>0);check(m.read([](){return uint64_t(200000);},200000).value);
    std::printf("snapshot 100000 writes, 300000 reads (%u valid, %u invalid), value %zu B, mailbox %zu B\n",good.load(),bad.load(),sizeof(CloneLiveOutput),sizeof(Mail));
}
