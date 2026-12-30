#include "pose_visual_commit.hpp"
#include <cassert>
#include <mutex>
#include <atomic>
#include <thread>
#include <cstdio>
#include <initializer_list>
using Gate=ase::PoseVisualCommit<std::mutex>;
using Status=Gate::Status;
struct Clock { uint64_t t=20; uint64_t operator()() const{return t;} };
// Deterministic stand-in for LockedCameraPool's callback/RAII return contract.
// Deliberately inject release delay and revocation after callback, before return.
struct Pool {
    struct Frame { uint64_t sequence=1,driver_us=10,received_us=15; } frame;
    Clock& clock; Gate& gate; uint64_t release=0; int change=0;
    bool held=false,available=true;
    explicit Pool(Clock& c,Gate& g):clock(c),gate(g){}
    template<class F> bool read(std::size_t,F f){
        if(!available)return false;
        uint8_t v=42;held=true;f(&v,1,frame);
        clock.t+=release;
        if(change==1)gate.invalidate();
        if(change==2){gate.stop();assert(!gate.retired());}
        held=false;return true;
    }
    template<class F> bool readExact(std::size_t c,uint64_t s,uint64_t t,F f){
        return s==frame.sequence&&t==frame.driver_us&&read(c,f);
    }
};
int main(){
    unsigned count=0;
    for(unsigned work=0;work<16;++work)for(unsigned release=0;release<16;++release)
    for(unsigned change=0;change<3;++change)for(unsigned age: {30u,60u}){
        Gate g;Clock c;Pool p(c,g);p.release=release;p.change=change;
        auto s=g.run(p,0,c,[&](const uint8_t* v,std::size_t,uint32_t& out){
            assert(p.held);out=*v;c.t+=work;return true;
        },45,age,0);
        auto expected=change?Status::revoked:c.t>=45?Status::late:c.t-10>=age?Status::stale:Status::accepted;
        assert(s==expected&&!p.held);Gate::Result r;
        assert(g.snapshot(c,age,r)==(expected==Status::accepted));
        if(expected==Status::accepted)assert(r.value==42&&r.finish==c.t);
        assert(g.retired()==(change==2));++count;
    }
    {Gate g;Clock c;Pool p(c,g);Gate::Result r;
     auto w=[](const uint8_t*,std::size_t,uint32_t& out){out=7;return true;};
     assert(g.run(p,0,c,w,100,50,0,2,10)==Status::empty);
     assert(g.run(p,0,c,w,100,50,0,1,10)==Status::accepted);
     assert(g.run(p,0,c,w,100,50,0)==Status::rejected);
     assert(g.snapshot(c,50,r)&&r.value==7);
     c.t=60;assert(!g.snapshot(c,50,r));
     g.invalidate();c.t=20;assert(!g.snapshot(c,50,r));
     assert(g.run(p,0,c,w,100,50,80)==Status::denied);
    }
    for(unsigned i=0;i<200;++i){
        Gate g;Clock c;Pool p(c,g);std::atomic<bool> entered{false},go{false};
        Status s=Status::denied;
        std::thread worker([&]{s=g.run(p,0,c,[&](const uint8_t*,std::size_t,uint32_t&){
            entered.store(true);while(!go.load())std::this_thread::yield();return true;
        },100,50,0);});
        while(!entered.load())std::this_thread::yield();
        g.stop();assert(!g.retired());go.store(true);worker.join();
        assert(s==Status::revoked&&g.retired()&&!p.held);
    }
    std::printf("PASS cases=%u stop_threads=200 gate_bytes=%zu result_bytes=%zu\n",count,sizeof(Gate),sizeof(Gate::Result));
}
