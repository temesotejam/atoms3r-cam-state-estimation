#pragma once
#include "pose_window_split.hpp"
namespace ase {
// One worker writes; supervisor reads counters only after completion.
// Synthetic pose success is Unknown, never physical observation freshness.
template<uint32_t Ticks, uint32_t Windows=50>
struct PoseProbeTelemetry {
    PoseWindowSplit<Ticks,Windows> ledger;
    uint32_t seen=0, late=0, lateReject=0, timelyReject=0, timelyUnknown=0;
    uint32_t reported=0, healthy=0, errors=0;
    void observe(uint32_t slot, bool onTime, bool ok) {
        const auto state=!onTime?PoseSlot::Late:(ok?PoseSlot::Unknown:PoseSlot::Reject);
        if(!ledger.record(slot,state)){++errors;return;}
        ++seen;
        if(!onTime){++late;if(!ok)++lateReject;}
        else if(ok)++timelyUnknown;
        else ++timelyReject;
        if(slot%Ticks==Ticks-1){
            const auto r=ledger.read(slot/Ticks);
            if(!r.timing||!r.quality||r.fresh||r.stale){++errors;return;}
            ++reported;
            if(r.healthy())++healthy;
        }
    }
    uint32_t unreported() const {return Windows-reported;}
    bool matches(uint64_t claimed,uint64_t oldLate,uint64_t oldDone,uint64_t rejects) const {
        return errors==0 && seen==claimed && late==oldLate+lateReject &&
            timelyUnknown==oldDone && timelyReject+lateReject==rejects &&
            seen==late+timelyReject+timelyUnknown;
    }
};
}
