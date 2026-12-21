#pragma once
#include <cstdint>
namespace ase {
// Single camera-task owner; reset only after pixel work has stopped.
// Sequence never repeats during service lifetime. Times are common-clock us,
// not calibrated exposure. Caller must clear the physical bank on invalidation.
class FrameReferenceGate {
public:
    struct Config { uint64_t minPair, maxPair, maxInputAge, maxResultAge; };
    enum class Status { busy, sequence, time, epoch, stale, config, skip, seed, candidate };
    struct Plan { Status status; uint64_t seq, stamp, epoch, refSeq, refStamp; };
    FrameReferenceGate(): FrameReferenceGate(Config{0,140000,50000,50000}) {}
    explicit FrameReferenceGate(Config c): c_(c) {}
    bool hasReference() const { return refSeq_!=0; }
    Plan begin(uint64_t seq,uint64_t stamp,uint64_t received,uint64_t now,uint64_t epoch) {
        if(pending_.seq) return reject(Status::busy);
        if(!validConfig()) return reject(Status::config);
        if(!seq || seq<=lastSeq_) return reject(Status::sequence);
        lastSeq_=seq; latestSeq_=0;
        if(!stamp || stamp>received || received>now || stamp<=lastStamp_) {
            invalidate(); return reject(Status::time);
        }
        lastStamp_=stamp;
        if(!epoch || now-stamp>c_.maxInputAge) {
            invalidate(); return reject(epoch?Status::stale:Status::epoch);
        }
        if(refEpoch_!=epoch) invalidate();
        if(refSeq_ && stamp-refStamp_<c_.minPair) return reject(Status::skip);
        const bool pair=refSeq_ && stamp-refStamp_<=c_.maxPair;
        pending_={pair?Status::candidate:Status::seed,seq,stamp,epoch,pair?refSeq_:0,pair?refStamp_:0};
        beginNow_=now; return pending_;
    }
    // captured = ALL slots belong to this frame; observation = usable tracking result.
    // Return true only if an observation is eligible for publication.
    bool finish(uint64_t seq,bool captured,bool observation,uint64_t now,uint64_t epoch) {
        if(!seq || pending_.seq!=seq) return false;
        const Plan p=pending_; pending_=reject(Status::time);
        if(!captured || epoch!=p.epoch || now<beginNow_ || now-p.stamp>c_.maxInputAge) {
            invalidate(); return false;
        }
        refSeq_=p.seq; refStamp_=p.stamp; refEpoch_=p.epoch;
        if(p.status!=Status::candidate || !observation) return false;
        latestSeq_=seq; finishNow_=now; return true;
    }
    // Call within the same synchronization transaction as the real epoch check
    // and result publication. A matching attempt consumes its ticket even on failure.
    bool publish(uint64_t seq,uint64_t now,uint64_t epoch) {
        if(!seq || latestSeq_!=seq) return false;
        latestSeq_=0;
        return epoch==refEpoch_ && now>=finishNow_ && now-refStamp_<=c_.maxResultAge;
    }
    void reset() { invalidate(); pending_=reject(Status::time); latestSeq_=0; }
private:
    static Plan reject(Status s) { return {s,0,0,0,0,0}; }
    bool validConfig() const { return c_.maxPair && c_.minPair<=c_.maxPair && c_.maxInputAge && c_.maxResultAge; }
    void invalidate() { refSeq_=refStamp_=refEpoch_=0; }
    Config c_;
    Plan pending_=reject(Status::time);
    uint64_t lastSeq_=0,lastStamp_=0,refSeq_=0,refStamp_=0,refEpoch_=0;
    uint64_t beginNow_=0,finishNow_=0,latestSeq_=0;
};
}
