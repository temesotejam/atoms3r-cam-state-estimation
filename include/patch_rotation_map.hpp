#pragma once
#include "shared_patch_consumer.hpp"
#include "rotation_map_observation.hpp"
namespace ase {
// Value-only adapter: call AFTER poll returns (no lease/history lock).
// Diagnostic posterior already includes IMU prior. Never feed back to IMU.
inline RotationMapInput patchMapInput(const SharedPatchConsumer::Observation& o,
                                      const SharedPatchConsumer::Calibration& cal) {
    RotationMapInput in{};
    in.refStamp=o.refStamp;in.stamp=o.stamp;in.epoch=o.epoch;
    in.fx=cal.fx;in.fy=cal.fy;in.cx=cal.cx;in.cy=cal.cy;
    in.count=o.count;
    if(in.count>16)return in;
    for(unsigned i=0;i<in.count;++i){
        const auto& m=o.matches[i];
        in.points[i]={m.predictedU,m.predictedV,m.x1+3.5f,m.y1+3.5f};
    }
    return in;
}
} // namespace ase
