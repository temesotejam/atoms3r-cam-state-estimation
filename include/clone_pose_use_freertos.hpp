#pragma once
#include "clone_pose_use_serialized.hpp"
#include "clone_capture_tag_freertos.hpp"
#include <esp_timer.h>
namespace ase {
// Separate stable internal-RAM mux, not a copy of another gate's mux.
// Only task context; no FreeRTOS calls, I/O or blocking in the critical region.
struct PoseUseBootClock {
    int64_t operator()() const {return esp_timer_get_time();}
};
template<class Snapshot,class Counter=uint64_t>
using PoseUseTargetSerialized=PoseUseSerialized<Snapshot,CloneCaptureTagSpinLock,PoseUseBootClock,Counter>;
} // namespace ase
