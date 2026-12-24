#include "locked_camera_pool.hpp"
#include <array>
#include <atomic>
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
using P=ase::LockedCameraPool<4,2,std::mutex>;
constexpr std::size_t B=19200;
void check(const uint8_t* data,std::size_t n,const P::Frame& f){
    assert(n==B && f.sequence && f.received_us==f.driver_us+1);
    for(std::size_t i=0;i<n;++i)assert(data[i]==uint8_t(f.driver_us+i));
}
int main(){
    P p;
    std::array<uint8_t,4*B> storage{};
    std::array<uint8_t,B> src{};
    assert(!p.bind(storage.data(),B,storage.size()-1));
    assert(p.bind(storage.data(),B,storage.size()));
    assert(!p.bind(storage.data(),B,storage.size()));
    assert(!p.read(0,check));
    assert(!p.publishCopy(src.data(),B-1,1,2));
    auto publish=[&](uint64_t n){
        for(std::size_t i=0;i<B;++i)src[i]=uint8_t(n+i);
        assert(p.publishCopy(src.data(),B,n,n+1));
    };
    P::Frame first{},second{};
    for(std::size_t i=0;i<B;++i)src[i]=uint8_t(100+i);
    assert(p.publishCopy(src.data(),B,100,101,&first));
    for(std::size_t i=0;i<B;++i)src[i]=uint8_t(101+i);
    assert(p.publishCopy(src.data(),B,101,102,&second));
    assert(first.sequence && second.sequence>first.sequence);
    assert(!p.publishCopy(src.data(),B-1,9,10,&first) && first.driver_us==100);
    assert(!p.readExact(0,first.sequence,101,check));
    assert(p.readExact(0,first.sequence,100,[&](const uint8_t* data,std::size_t n,const P::Frame& f){
        check(data,n,f);
        assert(f.sequence==first.sequence && !p.drained());
        // Producer can run inside callback; it cannot overwrite our leased slot.
        publish(102); publish(103); check(data,n,f);
    }));
    assert(p.drained());
    // At least one later reserve of the old first slot invalidates that ID.
    publish(104);
    assert(!p.readExact(0,first.sequence,100,check));
    assert(p.read(0,check));
    std::atomic<int> ready{0};
    std::atomic<bool> resume{false};
    auto stalled=[&](std::size_t c,uint64_t expected){
        assert(p.read(c,[&](const uint8_t* d,std::size_t n,const P::Frame& f){
            assert(f.driver_us==expected);check(d,n,f);
            assert(!p.read(c,check));
            ++ready;
            while(!resume.load())std::this_thread::yield();
            check(d,n,f);
        }));
    };
    publish(1);
    std::thread a(stalled,0,1);
    while(ready.load()!=1)std::this_thread::yield();
    publish(2);
    std::thread b(stalled,1,2);
    while(ready.load()!=2)std::this_thread::yield();
    assert(!p.drained());
    for(uint64_t i=3;i<=302;++i)publish(i);
    resume=true;a.join();b.join();
    assert(p.drained());
    assert(p.read(0,[](const uint8_t* d,std::size_t n,const P::Frame& f){assert(f.driver_us==302);check(d,n,f);}));
    std::atomic<bool> done{false};
    std::atomic<unsigned> reads{0};
    auto consumer=[&](std::size_t c){
        uint64_t last=0;
        do{
            assert(p.read(c,[&](const uint8_t* d,std::size_t n,const P::Frame& f){
                assert(f.driver_us>=last);last=f.driver_us;check(d,n,f);++reads;
            }));
        }while(!done.load());
    };
    std::thread c(consumer,0),d(consumer,1);
    for(uint64_t i=303;i<=2302;++i)publish(i);
    done=true;c.join();d.join();
    assert(p.drained());
    assert(p.read(1,[](const uint8_t* d,std::size_t n,const P::Frame& f){assert(f.driver_us==2302);check(d,n,f);}));
    std::printf("locked_camera_pool PASS size=%zu stalled=300/300 stress=2000 reads=%u\n",sizeof(p),reads.load());
}
