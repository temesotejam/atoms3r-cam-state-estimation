#pragma once
#include "clone_capture_tag_gate.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
namespace ase {
// Task context only; keep gate in internal RAM.
class CloneCaptureTagSpinLock {
    portMUX_TYPE mux_=portMUX_INITIALIZER_UNLOCKED;
public:
    void lock(){taskENTER_CRITICAL(&mux_);}
    void unlock(){taskEXIT_CRITICAL(&mux_);}
};
using CloneCaptureTargetTagGate=CloneCaptureTagGate<CloneCaptureTagSpinLock>;
} // namespace ase
