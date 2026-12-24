#include "shared_patch_consumer.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <vector>
using namespace ase;
int main(){
    using Pool=LockedCameraPool<4,2,std::mutex>;
    using History=ContinuousPoseHistory<128,std::mutex>;
    using C=SharedPatchConsumer;
    using S=C::Status;
    Pool pool; History history; C consumer;
    std::vector<uint8_t> storage(4*19200),img(19200,100),shift(19200,100),blank(19200,100);
    assert(pool.bind(storage.data(),19200,storage.size()));
    uint32_t rng=123456789;
    auto random=[&](){rng=rng*1664525u+1013904223u;return uint8_t(rng>>24);};
    // Reproduce the two textured cells of the selector unit regression.
    for(unsigned i=0;i<100u*176u*120u;++i)random();
    for(unsigned k:{0u,15u}){
        int x=4+int(k%4)*40,y=4+int(k/4)*30;
        for(int j=0;j<8;++j)for(int i=0;i<8;++i)img[(y+j)*160+x+i]=random();
    }
    for(int y=1;y<120;++y)for(int x=0;x<159;++x)shift[(y-1)*160+x+1]=img[y*160+x];
    const C::Calibration cal={{1,0,0,0},145,145,79.5f,59.5f};
    C::GridDiagnostics diag{};
    C::Observation last{};
    unsigned published=0;
    uint64_t now=0,nextGyro=5000;
    auto send=[&](const std::vector<uint8_t>& v,uint64_t stamp){
        now=stamp+20000;
        while(nextGyro<=now){
            assert(history.push(nextGyro,nextGyro,{1,0,0,0})==History::Push::stored);
            nextGyro+=5000;
        }
        assert(pool.publishCopy(v.data(),v.size(),stamp,now));
    };
    auto sink=[&](const C::Observation& o){last=o;++published;};
    auto poll=[&](){
        unsigned clocks=0;
        auto s=consumer.pollGrid(pool,0,history,[&]{if(++clocks==5)assert(pool.drained());return now;},cal,diag,sink);
        assert(pool.drained());return s;
    };
    assert(poll()==S::no_frame && !diag.attempted);
    send(img,100000);
    assert(poll()==S::seed && diag.attempted && diag.selectedMask==0x8001 && !diag.trackedMask);
    assert(poll()==S::rejected && !diag.attempted && !diag.selectedMask);
    send(shift,135000);
    assert(poll()==S::candidate && published==1 && last.count==2 && last.candidates==100);
    assert(diag.trackedMask==0x8001 && diag.selectedMask==0x8001);
    for(unsigned i=0;i<last.count;++i){
        const auto& m=last.matches[i];
        assert(m.x1==m.x0+1 && m.y1==m.y0-1 && m.sad==0);
    }
    send(blank,170000);
    assert(poll()==S::rejected && diag.attempted && !diag.selectedMask && published==1);
    send(img,205000);
    assert(poll()==S::seed && published==1);
    send(shift,240000);
    unsigned clocks=0;
    auto s=consumer.pollGrid(pool,0,history,[&]{
        if(++clocks==5){assert(pool.drained());history.invalidate();}
        return now;
    },cal,diag,sink);
    assert(s==S::no_observation && clocks==5 && published==1);
    send(img,275000);assert(poll()==S::seed);
    send(shift,310000);
    clocks=0;
    s=consumer.pollGrid(pool,0,history,[&]{
        if(++clocks==5){assert(pool.drained());return now+31000;}
        return now;
    },cal,diag,sink);
    assert(s==S::no_observation && clocks==5 && published==1 && pool.drained());
    // Optional timing path: real pool/history, no additional frame ownership.
    C timed;
    C::Timing timing{};
    auto timedPoll=[&](){
        uint64_t tick=now;
        auto result=timed.pollGrid(pool,0,history,[&]{return tick++;},cal,diag,sink,nullptr,&timing);
        assert(pool.drained());
        assert(timing.seq && timing.entry==now && timing.released>=timing.entry);
        return result;
    };
    send(img,345000);
    assert(timedPoll()==S::seed && timing.stamp==345000 && timing.received==365000);
    assert(timing.bracket==0 && timing.bracketAt==0);
    send(shift,380000);
    assert(timedPoll()==S::candidate && timing.stamp==380000 && timing.bracket==2);
    assert(timing.entry<=timing.bracketAt && timing.bracketAt<=timing.released);
    now=430000;
    assert(pool.publishCopy(img.data(),img.size(),410000,now));
    assert(timedPoll()==S::no_observation && timing.stamp==410000 && timing.bracket==1);
    assert(timedPoll()==S::rejected && timing.bracket==0 && timing.bracketAt==0);
    Pool emptyPool;
    assert(emptyPool.bind(storage.data(),19200,storage.size()));
    assert(timed.pollGrid(emptyPool,0,history,[&]{return now;},cal,diag,sink,nullptr,&timing)==S::no_frame);
    assert(!timing.seq && !timing.entry && !timing.released && !timing.bracketAt);
    std::printf("shared_grid_consumer PASS matches=%u candidates=%u diag_bytes=%zu\n",
        unsigned(last.count),unsigned(last.candidates),sizeof(diag));
}
