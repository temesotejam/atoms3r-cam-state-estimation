#pragma once
#include "clone_thermal_gyro_history.hpp"
#include <type_traits>
namespace ase {
// Task-context record, raw gyro in rad/s, timestamps in monotonic us.
// Producer advances seq on every acquisition attempt (including lost frames),
// starts at 1 after epoch switch, never wraps; carries held thermal sample.
struct CloneThermalImuRecord {
    uint64_t epoch,seq,stamp;
    ThermalBiasSample thermal;
    float w[3];
    bool broken;
};
static_assert(std::is_trivially_copyable<CloneThermalImuRecord>::value,"queue copy");
enum class ThermalImuAccept { ok,epoch,sequence,sample };
// Owner-only candidate: no concurrent access. Caller serializes producer stop,
// queue drain, visual ACK, history/owner rebase and epoch adoption. This class
// does not reset history, publish pose, or provide a cross-core barrier.
class CloneThermalImuIngress {
    uint64_t epoch_=0,lastSeq_=0;
public:
    bool adopt(const CloneThermalGyroHistory& h,uint64_t epoch){
        if(!epoch||epoch<=epoch_)return false;
        uint64_t t=0; const auto s=h.latestTime(epoch,t);
        if(s!=ThermalHistoryStatus::ok&&s!=ThermalHistoryStatus::count)return false;
        epoch_=epoch;lastSeq_=0;return true;
    }
    ThermalImuAccept accept(CloneThermalGyroHistory& h,const CloneThermalImuRecord& v,bool& gap){
        gap=false;
        if(!epoch_||v.epoch!=epoch_)return ThermalImuAccept::epoch;
        if(!v.seq||v.seq<=lastSeq_)return ThermalImuAccept::sequence;
        // Even the FIRST new-epoch record can be missing: rebase retains a seed.
        const bool broken=v.broken||v.seq-lastSeq_!=1;
        if(!h.push(epoch_,v.stamp,v.w[0],v.w[1],v.w[2],v.thermal,broken))
            return ThermalImuAccept::sample;
        lastSeq_=v.seq;gap=broken;return ThermalImuAccept::ok;
    }
    // Only after a matching producer stop ACK and confirmed empty FIFO.
    // ACK must contain final acquisition sequence, NOT final successful send.
    // Equality detects no unreceived tail; it does NOT certify prior intervals.
    bool tailComplete(uint64_t stoppedEpoch,uint64_t finalAttemptSeq) const {
        return epoch_&&stoppedEpoch==epoch_&&finalAttemptSeq==lastSeq_;
    }
};
} // namespace ase
