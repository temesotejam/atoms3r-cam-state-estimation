#pragma once
#include "clone_live_output.hpp"
#include "clone_live_snapshot.hpp"
#include "clone_capture_tag_freertos.hpp"
namespace ase {
// Stable internal RAM, task context only; independent mux from capture gate.
using CloneLiveTargetMailbox=CloneLiveSnapshotMailbox<CloneLiveOutput,CloneCaptureTagSpinLock>;
} // namespace ase
