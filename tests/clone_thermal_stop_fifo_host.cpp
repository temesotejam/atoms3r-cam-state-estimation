#include "clone_thermal_stop_fifo.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
#include <atomic>
using namespace ase;
// Standalone ABI-shaped fixture; actual thermal history is not linked here.
struct Thermal { uint64_t observed; float b[3]; };
struct Record { uint64_t epoch,seq,stamp; Thermal thermal; float w[3]; bool broken; };
struct Ingress { uint64_t epoch=1,seq=0,stamp=0;
    bool tailComplete(uint64_t e,uint64_t s) const {return e==epoch&&s==seq;}
    void accept(const Record& v){assert(v.epoch==epoch&&v.seq>seq);seq=v.seq;stamp=v.stamp;}
};
using Q=CloneThermalStopFifo<Record,16,std::mutex>;
using R=ThermalStopCheck;
int main(){
    unsigned cases=0,checks=0;
    for(unsigned n=0;n<=32;++n)for(unsigned budget=0;budget<=16;++budget){
        Q q;Ingress in;CloneThermalStopFence f;
        assert(f.request(1,1));assert(!f.request(1,2));
        for(unsigned i=1;i<=n;++i){Record v{};v.epoch=1;v.seq=i;v.stamp=1000*i;
            assert(q.send(v)==(i<=16));}
        ThermalStopAck a{1,1,n,1000*n};
        auto old=a;old.nonce=2;assert(f.check(old,q,in,0)==R::mismatch);++checks;
        old=a;old.epoch=2;assert(f.check(old,q,in,0)==R::mismatch);++checks;
        Record v{};for(unsigned i=0;i<budget&&q.receive(v);++i)in.accept(v);
        const bool remains=budget<(n<16?n:16);
        assert(f.check(a,q,in,in.stamp)==(remains?R::waiting:n>16?R::tail_missing:R::ready));++checks;
        while(q.receive(v))in.accept(v);
        assert(f.check(a,q,in,in.stamp)==(n>16?R::tail_missing:R::ready));++checks;
        if(n&&n<=16){assert(f.check(a,q,in,in.stamp+1)==R::tail_missing);++checks;}
        assert(f.finish(1));assert(!f.request(1,1));assert(f.request(2,2));
        assert(f.check(a,q,in,in.stamp)==R::mismatch);++checks;++cases;
    }
    Q q;std::atomic<bool> done{false};unsigned sent=0,received=0;uint64_t last=0;
    std::thread producer([&]{for(uint64_t i=1;i<=100000;++i){Record v{};v.epoch=1;v.seq=i;v.stamp=i*1000;v.w[0]=float(i);if(q.send(v))++sent;}done.store(true,std::memory_order_release);});
    auto consume=[&](const Record& v){assert(v.seq>last&&v.stamp==1000*v.seq&&v.w[0]==float(v.seq));last=v.seq;++received;};
    Record v{};while(!done.load(std::memory_order_acquire)){if(q.receive(v))consume(v);}
    while(q.receive(v))consume(v);
    producer.join();assert(q.empty()&&sent==received);
    std::printf("cases=%u checks=%u attempts=100000 sent=%u received=%u record=%zu queue=%zu fence=%zu ack=%zu\n",cases,checks,sent,received,sizeof(Record),sizeof(Q),sizeof(CloneThermalStopFence),sizeof(ThermalStopAck));
}
