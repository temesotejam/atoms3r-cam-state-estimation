#pragma once
#include "clone_publisher_guard.hpp"
#include "clone_capture_tag_freertos.hpp"
namespace ase {
// Task context, stable camera-service internal RAM. Reuse the same IDF
// spinlock policy as the capture tag, but each guard owns a separate mux.
// Never hold the mux while touching a driver, queue, notification or waiting.
template<class Endpoint>
using ClonePublisherTargetGuard=ClonePublisherGuard<Endpoint,CloneCaptureTagSpinLock>;
} // namespace ase
