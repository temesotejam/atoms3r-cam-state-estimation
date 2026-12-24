#include "clone_exact_worker.hpp"
#include "locked_camera_pool.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <mutex>
using namespace ase;
using Pool=LockedCameraPool<4,2,std::mutex>;
static constexpr std::size_t B=19200;
static CloneVisualSnapshot ticket(Pool::Frame f,Pool::Frame ref,uint64_t epoch=1,uint64_t cal=1){
    CloneVisualSnapshot s{};
    s.ticket={epoch,f.sequence,f.driver_us,ref.sequence,ref.driver_us,0,cal};
    assert(cloneBuildPoseLinearization({1,0,0,0},{1,0,0,0},{1,0,0,0},s.linearization));
    return s;
}
int main(){
    Pool pool;
    std::array<uint8_t,4*B> storage{};
    std::array<uint8_t,B> texture{},flat{};
    uint32_t rng=12345;
    for(auto& x:texture){rng=1664525u*rng+1013904223u;x=uint8_t(rng>>24);}
    assert(pool.bind(storage.data(),B,storage.size()));
    auto publish=[&](uint64_t time,bool blank=false){
        Pool::Frame f{};
        assert(pool.publishCopy(blank?flat.data():texture.data(),B,time,time+10,&f));
        return f;
    };
    CloneExactWorker worker;
    CloneExactWorker::Calibration cal{1,145,145,79.5f,59.5f};
    VisualQrScratch scratch{};
    Pool::Frame empty{};
    auto a=publish(10000);
    auto b=publish(20000);
    // Seed from old exact frame, not latest.
    auto r=worker.process(pool,0,ticket(a,empty),cal,scratch);
    assert(r.captured&&!r.usable&&r.bankSeq==a.sequence&&pool.drained());
    r=worker.process(pool,0,ticket(b,a),cal,scratch);
    assert(r.captured&&r.usable&&r.rank==3&&r.bankSeq==b.sequence&&pool.drained());
    for(unsigned i=0;i<r.rank;++i)assert(std::fabs(r.row[i][3])<.01f);
    auto c=publish(30000);
    auto wrong=ticket(c,a); // old ref, not bank b
    r=worker.process(pool,0,wrong,cal,scratch);
    assert(!r.captured&&!r.usable&&!r.bankSeq&&cloneSameTicket(r.ticket,wrong.ticket));
    r=worker.process(pool,0,ticket(c,empty),cal,scratch);
    assert(r.captured&&!r.usable&&r.bankSeq==c.sequence);
    auto d=publish(40000);
    auto e=publish(50000);
    (void)e;
    auto f=publish(60000);
    r=worker.process(pool,0,ticket(d,c),cal,scratch); // d overwritten
    assert(!r.captured&&!r.usable&&!r.bankSeq&&pool.drained());
    r=worker.process(pool,0,ticket(f,empty,2),cal,scratch);
    assert(r.captured&&!r.usable&&r.bankSeq==f.sequence);
    auto g=publish(70000,true);
    r=worker.process(pool,0,ticket(g,f,2),cal,scratch);
    assert(!r.captured&&!r.usable&&!r.bankSeq&&pool.drained()); // no new bank
    auto h=publish(80000);
    r=worker.process(pool,0,ticket(h,empty,2,2),cal,scratch);
    assert(!r.captured&&!r.usable&&!r.bankSeq); // stale calibration
    cal.id=2;
    r=worker.process(pool,0,ticket(h,empty,2,2),cal,scratch);
    assert(r.captured&&!r.usable&&r.bankSeq==h.sequence);
    auto i=publish(90000);
    auto bad=ticket(i,h,2,2);
    ++bad.ticket.stamp; // not raw pool stamp
    r=worker.process(pool,0,bad,cal,scratch);
    assert(!r.captured&&!r.usable&&!r.bankSeq&&pool.drained());
    std::printf("clone_exact_worker PASS sizeof=%zu scratch=%zu\n",sizeof(worker),sizeof(scratch));
}
