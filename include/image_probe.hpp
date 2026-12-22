#pragma once
#include "camera_frame.hpp"
namespace ase {
// Fixed QQVGA Y8 workload: one logical read per pixel, no image scratch.
struct ImageProbeStats { uint32_t sum=0, horizontal=0; };
inline bool imageProbeScan(const uint8_t* data, std::size_t bytes, ImageProbeStats& out){
    out=ImageProbeStats{};
    if(!data || bytes!=cameraBytes(false))return false;
    for(std::size_t y=0;y<cameraHeight;++y){
        const uint8_t* row=data+y*cameraWidth;
        int prev=row[0];out.sum+=uint32_t(prev);
        for(std::size_t x=1;x<cameraWidth;++x){
            const int v=row[x], d=v-prev;
            out.sum+=uint32_t(v);
            out.horizontal+=uint32_t(d<0?-d:d);
            prev=v;
        }
    }
    return true;
}
enum class ImageProbeDecision { fresh, duplicate, stale };
// Sequence is a ticket id, NOT a contiguous frame counter. received_us
// is host receive time, NOT exposure time. Never infer skipped frames from id.
inline ImageProbeDecision imageProbeDecision(uint64_t sequence,uint64_t last,
                                             uint64_t received,uint64_t now,
                                             uint64_t deadline){
    if(!sequence || sequence<=last)return ImageProbeDecision::duplicate;
    if(!received || received>now || now-received>=deadline)
        return ImageProbeDecision::stale;
    return ImageProbeDecision::fresh;
}
inline bool imageProbeOnTime(uint64_t received,uint64_t done,uint64_t deadline){
    return received && done>=received && done-received<=deadline;
}
}
