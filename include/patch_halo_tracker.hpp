#pragma once
#include "sparse_sad.hpp"
namespace ase {
// Owned reference tiles; capture all slots from ONE immutable reference frame.
// One owner/task only. No source pointer retained. Caller manages frame IDs and lifetime.
struct HaloPrediction { int x,y; bool valid; };
struct HaloSlot {
    uint8_t pixels[144];
    int x,y;
    bool valid;
    SadImage view() const { return {pixels,sizeof(pixels),12,12,12}; }
};
enum class HaloStatus : uint8_t { invalid, forward, quota, reverse, ok };
struct HaloTrack {
    SadMatch forward, backward;
    uint16_t candidates;
    HaloStatus status;
    bool retried;
};
struct HaloBatch {
    HaloTrack points[16];
    uint16_t candidates;
    uint8_t retries, accepted;
};
class PatchHaloTracker {
    HaloSlot slots_[16] = {};
    static bool retryable(SadStatus s) {
        return s==SadStatus::edge || s==SadStatus::residual || s==SadStatus::ambiguous;
    }
public:
    void clear() { for(auto& s:slots_) s.valid=false; }
    bool capture(unsigned i,const SadImage& ref,int x,int y) {
        if(i>=16) return false;
        auto& s=slots_[i]; s.valid=false;
        if(!ref.valid() || x<2 || y<2 || x>ref.width-10 || y>ref.height-10) return false;
        for(int j=0;j<12;++j) std::memcpy(s.pixels+12*j,ref.row(x-2,y-2+j),12);
        s.x=x; s.y=y; s.valid=true; return true;
    }
    const HaloSlot* slot(unsigned i) const { return i<16 && slots_[i].valid ? &slots_[i] : nullptr; }
    // Single batch per image pair. Quota is clamped to four; first eligible slot wins.
    // Counts actual SAD candidates, excluding gradient checks and copies.
    void track(const SadImage& dst,const HaloPrediction (&pred)[16],HaloBatch& out,unsigned quota=4) const {
        out=HaloBatch{};
        if(quota>4) quota=4;
        for(unsigned i=0;i<16;++i) {
            auto& t=out.points[i];
            if(!slots_[i].valid || !pred[i].valid) continue;
            const auto ref=slots_[i].view();
            const int x=pred[i].x,y=pred[i].y;
            t.forward=sparseSad(ref,dst,2,2,x,y,2);
            t.candidates=t.forward.candidates;
            if(retryable(t.forward.status)) {
                if(out.retries>=quota) t.status=HaloStatus::quota;
                else {
                    ++out.retries; t.retried=true;
                    t.forward=sparseSad(ref,dst,2,2,x,y,4);
                    t.candidates+=t.forward.candidates;
                }
            }
            if(t.forward.status==SadStatus::ok) {
                t.backward=sparseSad(dst,ref,t.forward.x,t.forward.y,2,2,2);
                t.candidates+=t.backward.candidates;
                t.status=t.backward.status==SadStatus::ok && t.backward.x==2 && t.backward.y==2
                    ? HaloStatus::ok : HaloStatus::reverse;
                if(t.status==HaloStatus::ok) ++out.accepted;
            } else if(t.status!=HaloStatus::quota) t.status=HaloStatus::forward;
            out.candidates+=t.candidates;
        }
    }
};
}
