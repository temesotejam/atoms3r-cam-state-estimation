// Isolated ABI/code-generation probe; not the production estimator.
#include "pose_window_split.hpp"
#ifdef ARDUINO
#include <Arduino.h>
#else
#include <cstdio>
#endif

using Ledger = ase::PoseWindowSplit<100,50>;
using ase::PoseSlot;
using ase::PoseWindowReport;
static Ledger ledger;

extern "C" __attribute__((noinline,noclone))
bool ase_probe_record(Ledger* l, uint32_t slot, PoseSlot state) {
    return l->record(slot,state);
}
extern "C" __attribute__((noinline,noclone))
PoseWindowReport ase_probe_read(const Ledger* l, uint32_t window) {
    return l->read(window);
}

// Single writer/readback only; the concurrent test remains in #205.
static bool exercise() {
    if (ase_probe_read(&ledger,0).timing) return false;
    for (uint32_t w=0; w<50; ++w) {
        for (uint32_t i=0; i<100; ++i) {
            if (i==0) continue; // known skipped slot
            const auto state = i==1 ? PoseSlot::Late :
                i==2 ? PoseSlot::Reject : i==3 ? PoseSlot::Unknown :
                i==4 ? PoseSlot::Stale : PoseSlot::Fresh;
            if (!ase_probe_record(&ledger,w*100+i,state)) return false;
        }
        const auto r=ase_probe_read(&ledger,w);
        if (!r.timing || !r.quality || r.healthy() || r.missing!=1 ||
            r.late!=1 || r.timely!=98 || r.reject!=1 || r.unknown!=1 ||
            r.stale!=1 || r.fresh!=95) return false;
        if (w && ase_probe_read(&ledger,w-1).timing) return false;
    }
    return !ase_probe_record(&ledger,5000,PoseSlot::Fresh) &&
           !ase_probe_read(&ledger,50).timing;
}

#ifdef ARDUINO
void setup() {
    Serial.begin(115200);
    delay(1000);
    const bool ok=exercise();
    Serial.printf("pose-window-atomic functional=%d sizeof=%u align=%u always32=%d lockFree=%d\n",
        int(ok),unsigned(sizeof(Ledger)),unsigned(alignof(Ledger)),
        int(__atomic_always_lock_free(4,nullptr)),int(ledger.lockFree()));
}
void loop() { delay(1000); }
#else
int main() {
    const bool ok=exercise();
    std::printf("pose-window-atomic functional=%d sizeof=%zu align=%zu always32=%d lockFree=%d\n",
        int(ok),sizeof(Ledger),alignof(Ledger),
        int(__atomic_always_lock_free(4,nullptr)),int(ledger.lockFree()));
    return ok ? 0 : 1;
}
#endif
