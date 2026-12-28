#pragma once
#include "clone_thermal_quality_latch.hpp"
namespace ase {
// Single serialized owner; strict full-axis retained-pose authorization only.
// Does not own payload, certify endpoint rate/temperature freshness, or implement
// independent late completion (#168). All latch mutations must go through here.
class CloneThermalRetainedLatch {
    CloneThermalQualityLatch latch_;
    uint64_t retainedSample_=0; // zero sentinel; initialize rejects zero time
public:
    const CloneThermalQualityLatch& exact() const {return latch_;}
    bool initialize(uint64_t e,uint64_t r,uint64_t t,bool evidence){
        return latch_.initialize(e,r,t,evidence);
    }
    // Conservative on rejected barriers as well: generation exhaustion can
    // mutate the underlying latch even when the operation reports failure.
    bool close(){retainedSample_=0;return latch_.close();}
    bool gap(){retainedSample_=0;return latch_.gap();}
    bool rebase(uint64_t e,uint64_t r,uint64_t t,bool continuous){
        retainedSample_=0;return latch_.rebase(e,r,t,continuous);
    }
    bool anchor(PoseAnchorEvidence kind,bool evidence,uint64_t t){
        retainedSample_=0;return latch_.anchor(kind,evidence,t);
    }
    bool advance(uint64_t t,PoseThermalProvenance q){
        if(!latch_.advance(t,q))return false;
        if(static_cast<unsigned>(latch_.quality())>=2)retainedSample_=0;
        return true;
    }
    // Only a consumed current-ticket nominal result can change the slot.
    // Invalid result is a persistent barrier until a new successful publish.
    // An old/duplicate completion is NOT a new fault notification; signal gap
    // separately if it discovers a genuine continuity fault.
    bool publish(PoseQualityTicket t,bool nominalValid){
        if(!latch_.publish(t,nominalValid))return false;
        retainedSample_=latch_.read(t,t.sampleUs,1,true)==3?t.sampleUs:0;
        return true;
    }
    bool read(PoseQualityTicket t,uint64_t now,uint64_t maxAge) const {
        const auto c=latch_.ticket();
        return retainedSample_&&maxAge&&t.sampleUs==retainedSample_&&
            t.epoch==c.epoch&&t.revision==c.revision&&t.generation==c.generation&&
            t.sampleUs<=c.sampleUs&&now>=c.sampleUs&&now-t.sampleUs<=maxAge&&
            static_cast<unsigned>(latch_.quality())<2;
    }
};
} // namespace ase
