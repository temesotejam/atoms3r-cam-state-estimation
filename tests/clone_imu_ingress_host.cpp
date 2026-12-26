#include "clone_imu_ingress.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <mutex>
#include <thread>
#include <atomic>
using namespace ase;
using S=GyroHistoryStatus;
using Q=CloneImuIngress<16,std::mutex>;
static CloneImuRecord record(uint64_t e,uint64_t s){return {e,s,(uint64_t(1)<<55)+2500*s,{1,2,3},false};}
int main(){
    Q q;CloneGyroHistory h;CloneImuHistoryIngress owner;
    assert(owner.reset(h,1)&&!owner.reset(h,1));
    for(unsigned i=1;i<=16;++i)assert(q.send(record(1,i)));
    assert(!q.send(record(1,17)));
    assert(owner.drain(q,h,0).dequeued==0);
    auto a=owner.drain(q,h,8);assert(a.dequeued==8&&a.accepted==8&&a.broken==0);
    assert(q.send(record(1,18)));
    a=owner.drain(q,h,32);assert(a.dequeued==9&&a.accepted==9&&a.broken==1);
    unsigned calls=0;auto apply=[&](uint64_t,uint64_t,const float (&)[3]){++calls;return true;};
    const auto t16=record(1,16).stamp,t18=record(1,18).stamp;
    assert(h.advance(1,t16,t18,7000,apply).status==S::gap&&calls==0);
    assert(q.send(record(1,19)));assert(owner.drain(q,h,1).accepted==1);
    assert(h.advance(1,t18,record(1,19).stamp,7000,apply).status==S::ok&&calls==1);
    auto bad=record(1,20);bad.w[0]=std::numeric_limits<float>::infinity();
    assert(q.send(bad)&&q.send(record(1,19))&&q.send(record(1,21)));
    a=owner.drain(q,h,3);assert(a.sampleRejected==1&&a.sequenceRejected==1&&a.accepted==1&&a.broken==1);
    auto explicitGap=record(1,22);explicitGap.broken=true;
    assert(q.send(explicitGap));assert(owner.drain(q,h,1).broken==1);
    auto backward=record(1,23);backward.stamp=record(1,22).stamp;
    assert(q.send(backward)&&q.send(record(1,24)));a=owner.drain(q,h,2);
    assert(a.sampleRejected==1&&a.accepted==1&&a.broken==1);
    assert(q.send(record(1,25))&&q.send(record(3,1))&&q.send(record(2,1))&&q.send(record(2,2)));
    assert(owner.reset(h,2));a=owner.drain(q,h,2);assert(a.epochRejected==2&&a.accepted==0);
    a=owner.drain(q,h,2);assert(a.accepted==2&&a.broken==0);
    calls=0;assert(h.advance(2,record(2,1).stamp,record(2,2).stamp,7000,apply).status==S::ok&&calls==1);
    // Enumerate backlog, arrivals and drain budgets on 16-slot FIFO; record
    // conservation and history rejection of gaps below maxGap are independent.
    unsigned cases=0;
    for(unsigned backlog=0;backlog<=16;++backlog)for(unsigned arrivals=0;arrivals<=40;++arrivals)for(unsigned budget=1;budget<=8;++budget){
        Q fifo;CloneGyroHistory hist;CloneImuHistoryIngress ingress;assert(ingress.reset(hist,1));
        unsigned sent=0,dropped=0,got=0,broken=0;uint64_t seq=0;
        for(unsigned i=0;i<backlog+arrivals;++i){if(fifo.send(record(1,++seq)))++sent;else ++dropped;}
        for(;;){auto d=ingress.drain(fifo,hist,budget);assert(d.dequeued<=budget&&d.dequeued==d.accepted);got+=d.accepted;broken+=d.broken;if(!d.dequeued)break;}
        assert(got==sent&&sent+dropped==seq&&broken==0);
        assert(fifo.send(record(1,++seq)));auto d=ingress.drain(fifo,hist,budget);
        assert(d.accepted==1&&d.broken==(dropped?1u:0u));++cases;
    }
    // Real host threads, drop-newest only, independently verify order and count.
    Q concurrent;std::atomic<bool> done{false};unsigned sent=0,dropped=0,received=0;uint64_t last=0;
    std::thread producer([&]{for(uint64_t i=1;i<=100000;++i){if(concurrent.send(record(1,i)))++sent;else ++dropped;}done.store(true);});
    auto read=[&](const CloneImuRecord& v){assert(v.epoch==1&&v.seq>last&&v.stamp==record(1,v.seq).stamp&&v.w[2]==3);last=v.seq;++received;};
    CloneImuRecord v{};
    while(!done.load()){if(concurrent.receive(v))read(v);else std::this_thread::yield();}
    while(concurrent.receive(v))read(v);
    producer.join();assert(sent+dropped==100000&&received==sent);
    std::printf("%u bounded cases; concurrent sent %u dropped %u received %u; record %zu B, queue %zu B, owner %zu B\n",cases,sent,dropped,received,sizeof(CloneImuRecord),sizeof(Q),sizeof(CloneImuHistoryIngress));
}
