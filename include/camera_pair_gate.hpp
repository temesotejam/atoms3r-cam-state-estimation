#pragma once
#include <cstdint>
namespace ase {
// Single camera-task owner. Times are common-clock driver/receive timestamps,
// NOT calibrated exposure times. No waiting, pixel ownership or fusion.
struct CameraPairGate {
    enum class Result { seed, candidate, bad_sequence, bad_time, stale, no_epoch, epoch_changed, gap };
    struct Pair { uint64_t t0,t1,epoch; };
    Result observe(uint64_t seq,uint64_t stamp,uint64_t received,uint64_t now,
                   uint64_t epoch,Pair& out) {
        if(!seq || seq<=lastSeq_) return Result::bad_sequence;
        lastSeq_=seq;
        if(!stamp || stamp>received || received>now || (lastStamp_ && stamp<=lastStamp_)) {
            refStamp_=refEpoch_=0; return Result::bad_time;
        }
        lastStamp_=stamp;
        if(now-stamp>100000) {refStamp_=refEpoch_=0;return Result::stale;}
        if(!epoch) {refStamp_=refEpoch_=0;return Result::no_epoch;}
        const uint64_t prev=refStamp_, pe=refEpoch_;
        refStamp_=stamp;refEpoch_=epoch;
        if(!prev)return Result::seed;
        if(pe!=epoch)return Result::epoch_changed;
        if(stamp-prev>100000 || now-prev>100000)return Result::gap;
        out={prev,stamp,epoch};return Result::candidate;
    }
private:
    uint64_t lastSeq_=0,lastStamp_=0,refStamp_=0,refEpoch_=0;
};
}
