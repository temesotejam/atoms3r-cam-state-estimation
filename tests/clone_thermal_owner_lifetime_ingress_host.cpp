#include "clone_thermal_owner_lifetime.hpp"
#include "clone_thermal_imu_ingress.hpp"
#include "clone_thermal_stop_fifo.hpp"
#include <cassert>
#include <iostream>
using namespace ase;
// Sequential host only; no claim about inter-core exclusion or parked producer.
struct SerialLock { void lock(){} void unlock(){} };
using RecordEnvelope=OwnerLifetimeEnvelope<CloneThermalImuRecord>;
using AckEnvelope=OwnerLifetimeEnvelope<ThermalStopAck>;
using Fifo=CloneThermalStopFifo<RecordEnvelope,4,SerialLock>;
using Fifo16=CloneThermalStopFifo<RecordEnvelope,16,SerialLock>;
using RawFifo16=CloneThermalStopFifo<CloneThermalImuRecord,16,SerialLock>;
using H=ThermalHistoryStatus;
using A=ThermalImuAccept;
using S=ThermalStopCheck;
CloneThermalImuRecord record(uint64_t e,uint64_t seq,uint64_t stamp,bool broken=false){
    return {e,seq,stamp,{stamp,{0.f,0.f,0.f}},{0.f,0.f,1.f},broken};
}
void seed(CloneThermalGyroHistory& h,CloneThermalImuIngress& i,uint64_t e,uint64_t t){
    assert(h.reset(e)&&i.adopt(h,e));bool gap=true;
    assert(i.accept(h,record(e,1,t),gap)==A::ok&&!gap);
    assert(i.accept(h,record(e,2,t+2500),gap)==A::ok&&!gap);
}
int main(){
    unsigned cases=0,oldRecords=0,oldAcks=0,rawFalseReady=0,rawFalseRecord=0,full=0;
    for(uint64_t e=1;e<=4;++e)for(uint64_t nonce=1;nonce<=3;++nonce)
    for(uint64_t t:{1000u,100000u,1000000u})for(bool oldBroken:{false,true})
    for(unsigned count=1;count<=4;++count)for(bool newGap:{false,true}){
        OwnerLifetimeCounter<> supervisor;const auto old=supervisor.issue(),cur=supervisor.issue();
        CloneThermalGyroHistory h,raw;CloneThermalImuIngress i,ri;seed(h,i,e,t);seed(raw,ri,e,t);
        const auto stale=record(e,3,t+5000,oldBroken);
        const auto live=record(e,newGap?4:3,t+7500);
        bool rawGap=false;assert(ri.accept(raw,stale,rawGap)==A::ok&&rawGap==oldBroken);++rawFalseRecord;
        Fifo q;CloneThermalStopFence fence;assert(fence.request(e,nonce));
        for(unsigned k=0;k<count;++k)assert(q.send(old.stamp(stale)));
        // An old envelope can still consume capacity until drained.
        if(count==4){assert(!q.send(cur.stamp(live)));++full;}
        RecordEnvelope p;unsigned callbacks=0;bool gap=true;
        for(unsigned k=0;k<count;++k){
            assert(q.receive(p));
            assert(!p.dispatch(cur,[&](const CloneThermalImuRecord& r){++callbacks;i.accept(h,r,gap);}));
            assert(callbacks==0&&gap);++oldRecords;
            uint64_t latest=0;assert(h.latestTime(e,latest)==H::ok&&latest==t+2500);
            assert(i.tailComplete(e,2)&&!i.tailComplete(e,3));
        }
        assert(q.empty());assert(q.send(cur.stamp(live)));
        const ThermalStopAck ack{e,nonce,live.seq,live.stamp};
        assert(fence.check(ack,q,i,t+2500)==S::waiting);
        assert(q.receive(p));assert(p.dispatch(cur,[&](const CloneThermalImuRecord& r){
            ++callbacks;assert(i.accept(h,r,gap)==A::ok);
        }));assert(callbacks==1&&gap==newGap&&q.empty());
        uint64_t latest=0;assert(h.latestTime(e,latest)==H::ok&&latest==live.stamp);
        unsigned intervals=0;auto result=h.advance(e,t,latest,10000,10000,true,
            [&](uint64_t,uint64_t,const float (&)[3]){++intervals;return true;});
        assert(result.status==(newGap?H::gap:H::ok));assert(intervals==(newGap?0u:2u));
        // Identical legacy fields can falsely certify a stop from the old owner.
        assert(fence.check(ack,q,i,latest)==S::ready);++rawFalseReady;
        S status=S::mismatch;unsigned ackCalls=0;
        const AckEnvelope staleAck=old.stamp(ack),liveAck=cur.stamp(ack);
        assert(!staleAck.dispatch(cur,[&](const ThermalStopAck& a){++ackCalls;status=fence.check(a,q,i,latest);if(status==S::ready)fence.finish(a.nonce);}));
        assert(ackCalls==0&&status==S::mismatch);++oldAcks;
        assert(liveAck.dispatch(cur,[&](const ThermalStopAck& a){++ackCalls;status=fence.check(a,q,i,latest);}));
        assert(ackCalls==1&&status==S::ready&&fence.finish(nonce));
        assert(fence.check(ack,q,i,latest)==S::mismatch);++cases;
    }
    std::cout<<"PASS cases="<<cases<<" stale_records="<<oldRecords<<" stale_acks="<<oldAcks
             <<" raw_false_record="<<rawFalseRecord<<" raw_false_ready="<<rawFalseReady<<" full="<<full<<'\n';
    std::cout<<"record "<<sizeof(CloneThermalImuRecord)<<" -> "<<sizeof(RecordEnvelope)
             <<" ACK "<<sizeof(ThermalStopAck)<<" -> "<<sizeof(AckEnvelope)
             <<" FIFO16 "<<sizeof(RawFifo16)<<" -> "<<sizeof(Fifo16)<<'\n';
}
