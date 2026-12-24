#include "shared_camera_pool.hpp"
#include <cassert>
#include <cstdio>
template <std::size_t S> void stalled(unsigned expected) {
    ase::CameraPool<S,2> p;
    typename ase::CameraPool<S,2>::Frame f;
    uint64_t payload[S]{};
    auto put=[&](uint64_t v) {
        auto w=p.reserve(); if(!w) return false;
        payload[w.slot]=v; assert(p.publish(w,v,v+1)); return true;
    };
    assert(put(1)); auto a=p.acquire(0,f); assert(a);
    assert(put(2)); auto b=p.acquire(1,f); assert(b);
    assert(put(3));
    unsigned n=0;
    for(unsigned i=0;i<300;++i) {
        n+=put(4+i);
        assert(payload[a.slot]==1 && payload[b.slot]==2);
    }
    assert(n==expected);
    assert(p.release(a) && p.release(b) && p.drained());
}
void exact() {
    using P=ase::CameraPool<4,2>;
    P p; P::Frame f;
    auto w=p.reserve(); assert(w && p.publish(w,10,11));
    auto x=p.reserve(); assert(x && p.publish(x,20,21));
    auto lease=p.acquireExact(0,w.id,10,f);
    assert(lease && lease.slot==w.slot && f.sequence==w.id);
    assert(!p.acquireExact(0,x.id,20,f));
    assert(!p.acquireExact(1,w.id,11,f) && f.sequence==w.id);
    assert(!p.acquireExact(1,lease.id,10,f));
    auto y=p.reserve(); assert(y && y.slot!=lease.slot && p.publish(y,30,31));
    assert(p.release(lease));
    auto z=p.reserve(); assert(z && z.slot==w.slot);
    // Metadata becomes unavailable at reserve, not at publish.
    assert(!p.acquireExact(0,w.id,10,f));
    assert(p.cancel(z));
    // Cancel cannot resurrect a potentially overwritten payload.
    assert(!p.acquireExact(0,w.id,10,f));
    auto old=p.acquireExact(0,x.id,20,f);
    assert(old && f.received_us==21 && p.release(old));
    auto latest=p.acquire(0,f);
    assert(latest && f.sequence==y.id && p.release(latest) && p.drained());
}
int main() {
    exact();
    using P=ase::CameraPool<4,2>;
    P p,other; P::Frame f;
    assert(!p.acquire(0,f) && !p.acquire(2,f));
    auto w=p.reserve(); assert(w && !p.reserve());
    assert(!p.acquire(0,f) && !p.drained());
    assert(p.cancel(w) && !p.cancel(w) && !p.publish(w,1,2));
    auto w2=p.reserve(); assert(w2 && w2.id!=w.id);
    assert(!p.cancel(w) && p.publish(w2,10,20));
    auto a=p.acquire(0,f);
    assert(a && f.sequence==w2.id && f.driver_us==10 && f.received_us==20);
    assert(!p.acquire(0,f) && !other.release(a));
    auto b=p.acquire(1,f); assert(b && b.slot==a.slot);
    assert(p.release(a));
    auto a2=p.acquire(0,f); assert(a2 && a2.slot==a.slot && a2.id!=a.id);
    assert(!p.release(a) && !p.drained());
    auto w3=p.reserve(); assert(w3 && w3.slot!=a2.slot);
    assert(!p.publish(a2,2,3) && !p.cancel(b));
    assert(p.publish(w3,30,40));
    assert(p.release(a2) && p.release(b) && p.drained());
    auto a3=p.acquire(0,f); assert(a3 && f.sequence==w3.id);
    assert(p.release(a3));
    stalled<3>(0); stalled<4>(300);
    P q; P::Ticket leases[2]{}, writer{};
    uint64_t payload[4]{}, expected[2]{}, latest=0, next=1;
    uint32_t rng=123456789u;
    for(unsigned i=0;i<100000;++i) {
        rng=rng*1664525u+1013904223u;
        unsigned op=(rng>>16)%7;
        if(op==0 && !writer) {
            writer=q.reserve(); assert(writer);
            for(const auto& t:leases) if(t) assert(t.slot!=writer.slot);
            payload[writer.slot]=next++;
        } else if(op==1 && writer) {
            latest=payload[writer.slot]; assert(q.publish(writer,i,i)); writer={};
        } else if(op==2 && writer) {
            assert(q.cancel(writer)); writer={};
        } else if(op>=3) {
            unsigned c=(op-3)%2;
            if(op<=4 && !leases[c]) {
                leases[c]=q.acquire(c,f);
                assert(bool(leases[c])==bool(latest));
                if(leases[c]) {expected[c]=latest; assert(payload[leases[c].slot]==latest);}
            } else if(op>=5 && leases[c]) {
                auto stale=leases[c]; assert(q.release(stale)); leases[c]={};
                assert(!q.release(stale));
            }
        }
        for(unsigned c=0;c<2;++c) if(leases[c]) assert(payload[leases[c].slot]==expected[c]);
    }
    if(writer) assert(q.cancel(writer));
    for(const auto& t:leases) if(t) assert(q.release(t));
    assert(q.drained());
    std::printf("shared_camera_pool PASS size=%zu ticket=%zu frame=%zu random=100000 stalled=0/300,300/300\n",
        sizeof(P),sizeof(P::Ticket),sizeof(P::Frame));
}
