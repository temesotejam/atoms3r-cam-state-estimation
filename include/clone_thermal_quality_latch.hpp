#pragma once
#include <cstdint>
namespace ase {
// Owner-serialized candidate, not a cross-core lock or an accuracy guarantee.
// Evidence and continuity are externally validated contracts. No automatic
// recovery from good local samples, and no position validity implied.
enum class PoseThermalProvenance : uint8_t { none, fresh, stale, missing };
enum class PoseAnchorEvidence : uint8_t { relative, tilt, full };
struct PoseQualityTicket {
    uint64_t epoch, revision, generation, sampleUs;
};
class CloneThermalQualityLatch {
    uint64_t epoch_=0, revision_=0, generation_=0, sample_=0;
    uint8_t axes_=0, published_=0;
    PoseThermalProvenance quality_=PoseThermalProvenance::missing;
    bool open_=false, consumed_=false, fault_=false;
    bool invalidate(){
        published_=0; consumed_=false;
        if(generation_==UINT64_MAX){fault_=true;open_=false;axes_=0;return false;}
        ++generation_;return true;
    }
    bool match(const PoseQualityTicket& t) const {
        return t.epoch==epoch_&&t.revision==revision_&&t.generation==generation_&&t.sampleUs==sample_;
    }
public:
    // Initial anchor is independently validated by the caller; default closed.
    bool initialize(uint64_t epoch,uint64_t revision,uint64_t time,bool fullEvidence){
        if(generation_||!epoch||!time||!fullEvidence)return false;
        epoch_=epoch;revision_=revision;sample_=time;generation_=1;axes_=3;
        quality_=PoseThermalProvenance::none;open_=true;return true;
    }
    bool close(){if(!open_)return false;open_=false;return invalidate();}
    bool rebase(uint64_t epoch,uint64_t revision,uint64_t boundary,bool continuous){
        if(open_||fault_||!generation_||epoch<=epoch_||revision<=revision_||boundary!=sample_)return false;
        if(!invalidate())return false;
        epoch_=epoch;revision_=revision;if(!continuous)axes_=0;open_=true;return true;
    }
    bool gap(){if(!open_)return false;axes_=0;return invalidate();}
    bool advance(uint64_t time,PoseThermalProvenance q){
        if(!open_||time<=sample_||static_cast<unsigned>(q)>3)return false;
        sample_=time;published_=0;consumed_=false;
        if(static_cast<unsigned>(q)>static_cast<unsigned>(quality_))quality_=q;
        return true;
    }
    bool anchor(PoseAnchorEvidence kind,bool evidence,uint64_t time){
        if(!open_||!evidence||time!=sample_||
           (kind!=PoseAnchorEvidence::tilt&&kind!=PoseAnchorEvidence::full))return false;
        if(!invalidate())return false;
        if(kind==PoseAnchorEvidence::full){axes_=3;quality_=PoseThermalProvenance::none;}
        else axes_|=1;
        return true;
    }
    PoseQualityTicket ticket() const {return {epoch_,revision_,generation_,sample_};}
    PoseThermalProvenance quality() const {return quality_;}
    // One result per state/sample ticket. Failed local output replaces success;
    // caller must attach this ticket to the actual computed payload, not restamp it.
    bool canPublish(PoseQualityTicket t) const {return open_&&match(t)&&!consumed_;}
    bool publish(PoseQualityTicket t,bool nominalValid){
        if(!canPublish(t))return false;
        consumed_=true;published_=nominalValid?axes_:0;return true;
    }
    // Returns valid-axis mask for the tagged value, checked by serialized owner.
    // Does not revoke already copied poses or protect an external actuator commit.
    uint8_t read(PoseQualityTicket t,uint64_t now,uint64_t maxAge,bool strict) const {
        if(!open_||!match(t)||!maxAge||now<sample_||now-sample_>maxAge)return 0;
        if(strict&&static_cast<unsigned>(quality_)>=2)return 0;
        return published_;
    }
};
} // namespace ase
