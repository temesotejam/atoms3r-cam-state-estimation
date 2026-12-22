#include "patch_rotation_map.hpp"
#include <cassert>
#include <cstdio>
#include <mutex>
#include <vector>
using namespace ase;
// Real existing pool/history/gate/tracker; deterministic synthetic image.
int main(){
    using Pool=LockedCameraPool<4,2,std::mutex>;
    using History=ContinuousPoseHistory<128,std::mutex>;
    Pool pool;
    History history;
    SharedPatchConsumer consumer;
    std::vector<uint8_t> storage(4*19200),img(19200),shift(19200);
    assert(pool.bind(storage.data(),19200,storage.size()));
    uint32_t rng=17;
    for(auto& v:img){rng=rng*1664525u+1013904223u;v=uint8_t(rng>>24);}
    for(int y=0;y<120;++y)for(int x=0;x<159;++x)shift[y*160+x+1]=img[y*160+x];
    SharedPatchConsumer::Point points[16];
    for(int i=0;i<16;++i)points[i]={16+(i%4)*34,12+(i/4)*24};
    const SharedPatchConsumer::Calibration cal={{1,0,0,0},145,145,79.5f,59.5f};
    using S=SharedPatchConsumer::Status;
    unsigned published=0;
    SharedPatchConsumer::Observation last{};
    auto sink=[&](const SharedPatchConsumer::Observation& o){last=o;++published;};
    uint64_t now=0, nextGyro=5000;
    auto advance=[&](uint64_t stamp){
        now=stamp+20000;
        while(nextGyro<=now){
            assert(history.push(nextGyro,nextGyro,{1,0,0,0})==History::Push::stored);
            nextGyro+=5000;
        }
    };
    auto send=[&](const std::vector<uint8_t>& v,uint64_t stamp){
        advance(stamp);
        assert(pool.publishCopy(v.data(),v.size(),stamp,now));
    };
    SharedPatchConsumer::WorkDiagnostics work{123,4,true};
    auto poll=[&](){auto s=consumer.poll(pool,0,history,[&]{return now;},cal,points,sink,&work);assert(pool.drained());return s;};
    assert(poll()==S::no_frame);
    assert(!work.ran && work.candidates==0 && work.retries==0);
    SharedPatchConsumer::GridDiagnostics grid{};
    work={123,4,true};
    assert(consumer.pollGrid(pool,0,history,[&]{return now;},cal,grid,sink,&work)==S::no_frame);
    assert(!work.ran && work.candidates==0 && work.retries==0);
    send(img,100000);assert(poll()==S::seed);assert(!work.ran && work.candidates==0);
    assert(poll()==S::rejected);assert(!work.ran && work.candidates==0);
    send(shift,135000);assert(poll()==S::candidate);
    assert(published==1 && last.count==16 && last.refStamp==100000 && last.stamp==135000);
    for(unsigned i=0;i<last.count;++i){
        assert(last.matches[i].x0==points[i].x && last.matches[i].y0==points[i].y);
        assert(last.matches[i].x1==points[i].x+1 && last.matches[i].y1==points[i].y && last.matches[i].sad==0);
    }
    assert(last.candidates==800 && last.retries==0);
    assert(work.ran && work.candidates==last.candidates && work.retries==last.retries);
    // Identity IMU projection, +1px image translation: common-depth nuisance.
    auto input=patchMapInput(last,cal);
    for(unsigned i=0;i<input.count;++i){
        assert(std::fabs(input.points[i].u-(points[i].x+3.5f))<1e-4f);
        assert(std::fabs(input.points[i].v-(points[i].y+3.5f))<1e-4f);
        assert(input.points[i].mU==points[i].x+4.5f);
    }
    auto map=estimateRotationMap(input);
    assert(map.status==RotationMapStatus::candidate);
    for(float d:map.delta)assert(std::fabs(d)<1e-5f);
    assert(map.fresh(now,history.epoch(),50000));
    assert(!map.fresh(map.stamp+50001,history.epoch(),50000));
    assert(!map.fresh(now,history.epoch()+1,50000));
    // Nonidentity projection must keep subpixel centers, not rounded search origins.
    RotationPrediction r;
    assert(r.build({1,0,0,0},{.99995f,0,0,.01f},cal.ci,cal.fx,cal.fy,cal.cx,cal.cy));
    float u,v,pu,pv;int px,py;
    assert(r.project(19.5f,15.5f,u,v));
    assert(r.patch(16,12,160,120,px,py,&pu,&pv));
    assert(pu==u && pv==v);
    assert(std::fabs(pu-(px+3.5f))>1e-3f || std::fabs(pv-(py+3.5f))>1e-3f);
    assert(poll()==S::rejected && published==1);
    assert(!work.ran && work.candidates==0);
    // Force partial capture failure: bank and gate must be invalidated.
    send(shift,170000);points[15].x=159;assert(poll()==S::rejected);
    assert(work.ran && work.candidates==800 && work.retries==0 && published==1);
    points[15].x=118;
    send(img,205000);assert(poll()==S::seed);
    send(shift,240000);
    // A reset exactly on the post-lease clock call must prevent publication.
    unsigned clocks=0;
    auto s=consumer.poll(pool,0,history,[&]{
        if(++clocks==3){assert(pool.drained());history.invalidate();}
        return now;
    },cal,points,sink,&work);
    assert(s==S::no_observation && clocks==3 && published==1 && pool.drained());
    assert(work.ran && work.candidates==800 && work.retries==0);
    send(img,275000);assert(poll()==S::seed);
    send(shift,310000);
    // Age expires after release: no publication even with a valid pair.
    clocks=0;
    s=consumer.poll(pool,0,history,[&]{
        if(++clocks==3){assert(pool.drained());return now+31000;}
        return now;
    },cal,points,sink,&work);
    assert(s==S::no_observation && clocks==3 && published==1 && pool.drained());
    assert(work.ran && work.candidates==800 && work.retries==0);
    std::printf("shared_patch_consumer PASS matches=%u candidates=%u consumer_bytes=%zu observation_bytes=%zu\n",
        unsigned(last.count),unsigned(last.candidates),sizeof(consumer),sizeof(last));
}
