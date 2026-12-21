#include "pose_history_writer.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
using namespace ase;
using W=PoseHistoryWriter<128,std::mutex>;
using R=W::Result;
int main(){
    AsyncTilt f; W w; auto& h=w.history(); W::History::Pair p{};
    const Vec3 gyro{0,0,1}, gravity{0,0,1}, badAccel{0,0,2};
    assert(w.sample(f,0)==R::unchanged);
    assert(f.reset({1,0,0,0},{0,0,0}));
    assert(f.gyro(0,gyro));
    assert(!f.accel(0,gravity)); // first observation does not correct
    assert(w.sample(f,100)==R::stored); const auto e=h.epoch(); assert(e);
    assert(w.sample(f,200)==R::unchanged);
    assert(!f.accel(3000,badAccel)); // rejected, but state advanced
    AsyncPoseState s{}; assert(f.snapshot(3100,s)&&s.stateUs==3000&&s.gyroUs==0);
    assert(w.sample(f,3100)==R::stored); assert(!h.pair(0,3000,e,p));
    assert(f.gyro(5000,gyro));assert(w.sample(f,5100)==R::stored);
    assert(h.pair(0,3000,e,p)); assert(p.second.a.t==3000&&p.second.b.t==3000);
    // A separately arriving same-time accel changes an already stored quaternion.
    assert(f.accel(5000,{0.2f,0,0.98f}));
    assert(w.sample(f,5200)==R::invalidated); assert(!h.epoch());
    assert(w.sample(f,5300)==R::unchanged);
    assert(f.gyro(10000,gyro));assert(w.sample(f,10100)==R::stored);
    const auto e2=h.epoch();assert(e2!=e);
    assert(!f.accel(15000,badAccel));assert(w.sample(f,15100)==R::stored);
    assert(!h.pair(10000,15000,e2,p));
    assert(!f.accel(20000,badAccel));assert(w.sample(f,20100)==R::stored);
    assert(f.gyro(25000,gyro));assert(w.sample(f,25100)==R::stored);
    const auto e3=h.epoch();assert(e3!=e2);assert(!h.pair(10000,15000,e2,p));
    assert(w.sample(f,45001)==R::invalidated);assert(!h.epoch());
    assert(w.sample(f,46000)==R::unchanged);
    // Explicit reset, same monotonic clock. No pre-reset data survives.
    w.invalidate(); assert(f.reset({1,0,0,0},{0,0,0}));
    assert(f.gyro(50000,gyro));assert(w.sample(f,50100)==R::stored);
    assert(h.epoch()!=e3);
    unsigned stored=0, unchanged=0;
    // 200 Hz gyro, 100 Hz accel, ten phases. Poll at 1 ms, same-time events grouped.
    for(unsigned phase=0;phase<10;++phase){
        W x; AsyncTilt a;assert(a.reset({1,0,0,0},{0,0,0}));
        unsigned n=0;
        for(unsigned ms=0;ms<1000;++ms){
            const uint64_t t=ms*1000;
            if(ms%5==0)assert(a.gyro(t,gyro));
            if(ms%10==phase)a.accel(t,gravity);
            const auto r=x.sample(a,t+100);
            if(r==R::stored){++n;++stored;}else{assert(r==R::unchanged);++unchanged;}
        }
        const unsigned expected=(phase%5==0)?200:300;
        assert(n==expected);
    }
    std::printf("phase stored=%u unchanged=%u sizeofState=%zu sizeofWriter=%zu sizeofHistory=%zu PASS\n",stored,unchanged,sizeof(AsyncPoseState),sizeof(W),sizeof(W::History));
}
