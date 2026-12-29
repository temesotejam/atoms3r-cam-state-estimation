#pragma once
#include "clone_thermal_retained_latch.hpp"
#include <cmath>
namespace ase {
// Snapshot is the #173 ThermalPoseSnapshot shape. Only the serialized owner
// may build/publish trusted payloads; no external snapshot is authorized by read.
// Noncopyable slot; callers still must isolate old producer work across lifetimes.
// All methods require external serialization; no replay or lock here.
enum class RetainedPublish { rejected, invalidated, stored };
template<class Snapshot>
class CloneThermalRetainedSlot {
    CloneThermalRetainedLatch latch_;
    Snapshot slot_{};
    static bool same(PoseQualityTicket a,PoseQualityTicket b){
        return a.epoch==b.epoch&&a.revision==b.revision&&a.generation==b.generation&&a.sampleUs==b.sampleUs;
    }
    static bool fresh(const Snapshot& s,uint64_t now){
        return s.ticket.sampleUs&&s.observedUs&&s.observedUs<=s.ticket.sampleUs&&
            s.builtUs>=s.ticket.sampleUs&&now>=s.builtUs&&s.maxGyroAgeUs&&s.maxThermalAgeUs&&
            now-s.ticket.sampleUs<=s.maxGyroAgeUs&&now-s.observedUs<=s.maxThermalAgeUs;
    }
    static bool numeric(const Snapshot& s){
        const float n=s.q.w*s.q.w+s.q.x*s.q.x+s.q.y*s.q.y+s.q.z*s.q.z;
        return n>=.99f&&n<=1.01f&&std::isfinite(s.rate.x)&&std::isfinite(s.rate.y)&&std::isfinite(s.rate.z);
    }
public:
    CloneThermalRetainedSlot()=default;
    CloneThermalRetainedSlot(const CloneThermalRetainedSlot&)=delete;
    CloneThermalRetainedSlot& operator=(const CloneThermalRetainedSlot&)=delete;
    PoseQualityTicket ticket() const {return latch_.exact().ticket();}
    bool initialize(uint64_t e,uint64_t r,uint64_t t,bool evidence){return latch_.initialize(e,r,t,evidence);}
    bool close(){return latch_.close();}
    bool gap(){return latch_.gap();}
    bool rebase(uint64_t e,uint64_t r,uint64_t t,bool continuous){return latch_.rebase(e,r,t,continuous);}
    bool anchor(PoseAnchorEvidence k,bool evidence,uint64_t t){return latch_.anchor(k,evidence,t);}
    bool advance(uint64_t t,PoseThermalProvenance q){return latch_.advance(t,q);}
    // Null denotes current completion failure. Mismatched tags are rejected,
    // not new fault notifications. Malformed matching payload consumes failure.
    // No mutable latch/reference exposed. Old slot bytes may remain inaccessible.
    RetainedPublish publish(PoseQualityTicket t,const Snapshot* candidate,uint64_t now){
        if(!same(t,ticket())||(candidate&&!same(t,candidate->ticket)))return RetainedPublish::rejected;
        const bool valid=candidate&&fresh(*candidate,now)&&numeric(*candidate);
        if(!latch_.publish(t,valid))return RetainedPublish::rejected;
        if(!valid||!latch_.read(t,now,candidate->maxGyroAgeUs))return RetainedPublish::invalidated;
        slot_=*candidate;
        return RetainedPublish::stored;
    }
    // Synchronous trusted builder: uses this slot's exact latch, not a second
    // mirrored latch. No reentry/mutation by callback; no reference may escape.
    // Rejected old tickets do not run the builder. Current failures consume
    // the completion through publish(), including freshness/quality checks.
    template<class Build>
    RetainedPublish buildAndPublish(PoseQualityTicket t,uint64_t now,Build build){
        if(!latch_.exact().canPublish(t))return RetainedPublish::rejected;
        Snapshot candidate{};
        const bool ok=build(latch_.exact(),candidate);
        return publish(t,ok?&candidate:nullptr,now);
    }
    // Clock returns signed int64_t microseconds in the history clock domain.
    // Serialized, non-reentrant callbacks; no lock or independent producer.
    // Completion time is sampled after build, not a hardware commit timestamp.
    template<class Clock,class Build>
    RetainedPublish buildAndPublishTimed(PoseQualityTicket t,Clock clock,Build build){
        if(!latch_.exact().canPublish(t))return RetainedPublish::rejected;
        const int64_t begin=clock();
        if(begin<0||uint64_t(begin)<t.sampleUs)return publish(t,nullptr,0);
        Snapshot candidate{};
        const bool ok=build(latch_.exact(),uint64_t(begin),candidate);
        const int64_t end=clock();
        if(!ok||end<begin||!same(t,candidate.ticket)||candidate.builtUs!=uint64_t(begin))
            return publish(t,nullptr,0);
        candidate.builtUs=uint64_t(end);
        return publish(t,&candidate,uint64_t(end));
    }
    // Metadata-only revalidation of an already captured retained ticket.
    // Unlike ticket(), this checks the retained sample after normal advance.
    // Caller must check owner identity, policy revision and use deadline in
    // the SAME serialization domain as any logical output commitment.
    // Does not authenticate arbitrary payloads or revoke previously copied data.
    bool matchesRetained(PoseQualityTicket expected,uint64_t now) const {
        return same(expected,slot_.ticket)&&fresh(slot_,now)&&
            latch_.read(slot_.ticket,now,slot_.maxGyroAgeUs);
    }
    // Copy only this owner's retained bytes. Output unchanged on failure.
    // Valid at now only, not a revocable lease or an actuator commit guarantee.
    bool read(uint64_t now,Snapshot& out) const {
        if(!fresh(slot_,now)||!latch_.read(slot_.ticket,now,slot_.maxGyroAgeUs))return false;
        out=slot_;return true;
    }
};
} // namespace ase
