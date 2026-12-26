#pragma once
#include "clone_imu_ingress.hpp"
#include "clone_capture_tag_freertos.hpp"
namespace ase {
// Internal RAM; task context only; independent lock from image and pose gates.
template<unsigned Capacity> using CloneImuTargetIngress=CloneImuIngress<Capacity,CloneCaptureTagSpinLock>;
} // namespace ase
