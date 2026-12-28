#include "clone_thermal_owner_lifetime.hpp"
#include "clone_thermal_stop_fifo.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
// Deterministic, serialized FIFO contract test; not the actual IMU type or RTOS.
struct Record { uint64_t seq, stamp, reserved[6]; };
struct SerialLock { void lock(){} void unlock(){} };
using Packet=OwnerLifetimeEnvelope<Record>;
struct Counts { unsigned cases=0, drained=0, timeouts=0, lateFull=0, maxRounds=0; };
template<unsigned N> Counts exercise(){
    Counts c;
    for(unsigned depth=0;depth<=N;++depth)for(bool lastSend:{false,true})
    for(unsigned budget:{1u,2u,4u,8u})for(unsigned timeout:{0u,1u,3u}){
        ++c.cases;
        OwnerLifetimeCounter<> supervisor;
        const auto old=supervisor.issue(),current=supervisor.issue();
        CloneThermalStopFifo<Packet,N,SerialLock> q;
        for(unsigned i=0;i<depth;++i)assert(q.send(old.stamp(Record{i+1,100+i,{}})));
        unsigned queued=depth;
        // A final attempt may occur before the producer parks. Identity does
        // not protect capacity. Simulate the external park proof AFTER it.
        if(lastSend){
            const bool ok=q.send(old.stamp(Record{depth+1,100+depth,{}}));
            assert(ok==(depth<N));if(ok)++queued;else ++c.lateFull;
        }
        const bool parked=true; // assumed proof; no live task in this test
        unsigned rounds=0,removed=0;Packet p{};
        while(!q.empty()){
            assert(parked);
            if(rounds==timeout)++c.timeouts; // timeout is diagnostic only
            for(unsigned i=0;i<budget&&q.receive(p);++i){
                Record r{};assert(p.copyFor(old,r)&&r.seq==removed+1);
                assert(!p.copyFor(current,r));++removed;
            }
            ++rounds;
        }
        assert(removed==queued&&rounds==(queued+budget-1)/budget);
        c.drained+=removed;if(rounds>c.maxRounds)c.maxRounds=rounds;
        // Restart only after park and drain. Full clean capacity is available.
        assert(parked&&q.empty());
        for(unsigned i=0;i<N;++i)assert(q.send(current.stamp(Record{i+1,100+i,{}})));
        assert(!q.send(current.stamp(Record{N+1,100+N,{}})));
        for(unsigned i=0;i<N;++i){Record r{};assert(q.receive(p));
            assert(p.copyFor(current,r)&&r.seq==i+1&&!p.matches(old));}
        assert(q.empty());
    }
    // Counterexample: empty() before park is not a restart proof. A delayed
    // old send consumes one slot even though every old payload is rejectable.
    for(unsigned i=0;i<=N;++i){
        OwnerLifetimeCounter<> supervisor;
        const auto old=supervisor.issue(),current=supervisor.issue();
        CloneThermalStopFifo<Packet,N,SerialLock> q;
        for(unsigned j=0;j<i;++j)assert(q.send(old.stamp(Record{j+1,100+j,{}})));
        Packet p{};while(q.receive(p)){}assert(q.empty());
        assert(q.send(old.stamp(Record{99,199,{}}))); // delayed old attempt
        unsigned sent=0;for(unsigned j=0;j<N;++j)
            sent+=q.send(current.stamp(Record{j+1,100+j,{}}));
        assert(sent==N-1);assert(q.receive(p)&&!p.matches(current));
    }
    std::printf("capacity=%u cases=%u drained=%u timeoutWhileNonempty=%u finalOldSendFull=%u maxRounds=%u prematureRestart=%u fifoBytes=%zu\n",
        N,c.cases,c.drained,c.timeouts,c.lateFull,c.maxRounds,N+1,sizeof(CloneThermalStopFifo<Packet,N,SerialLock>));
    return c;
}
int main(){
    const auto a=exercise<1>(),b=exercise<4>(),c=exercise<16>();
    assert(a.cases+b.cases+c.cases==576);
    std::printf("PASS cases=%u drained=%u timeoutWhileNonempty=%u finalOldSendFull=%u record=%zu packet=%zu\n",
        a.cases+b.cases+c.cases,a.drained+b.drained+c.drained,a.timeouts+b.timeouts+c.timeouts,
        a.lateFull+b.lateFull+c.lateFull,sizeof(Record),sizeof(Packet));
}
