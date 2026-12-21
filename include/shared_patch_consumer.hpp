#pragma once
#include "frame_reference_gate.hpp"
#include "patch_halo_tracker.hpp"
#include "rotation_prediction.hpp"
#include "locked_camera_pool.hpp"
#include "continuous_pose_history.hpp"

namespace ase {
// Single consumer owner; no heap, no retained frame pointers. All coordinates
// are 8x8 top-left in the same Y8 image, calibration supplied by caller.
// Diagnostic only: output is NOT a rotation measurement or a fusion update.
class SharedPatchConsumer {
public:
    struct Point { int x,y; };
    struct Calibration { Quat ci; float fx,fy,cx,cy; };
    struct Match { int16_t x0,y0,x1,y1; uint16_t sad; };
    struct Observation {
        uint64_t seq,stamp,refStamp,epoch;
        Match matches[16];
        uint16_t candidates;
        uint8_t count,retries;
    };
    enum class Status { no_frame, rejected, seed, no_observation, candidate };
    explicit SharedPatchConsumer(FrameReferenceGate::Config c={0,140000,50000,50000}):gate_(c){}
    // Clock returns monotonic common-clock us. Points are externally selected;
    // all 16 slots must be valid for a reference commit. One call per poll;
    // duplicate sequence or intentional skip performs no tracking/capture.
    // Publish is a bounded value copy under the history lock, AFTER read()
    // releases the image lease. No nested locks or blocking inside publish.
    template<class Pool,class History,class Clock,class Publish>
    Status poll(Pool& pool,unsigned client,History& history,Clock clock,
                const Calibration& cal,const Point (&points)[16],Publish publish) {
        Observation obs{};
        Status status=Status::no_frame;
        bool eligible=false;
        pool.read(client,[&](const uint8_t* data,std::size_t bytes,const typename Pool::Frame& f){
            status=Status::rejected;
            const uint64_t now=clock();
            const auto plan=gate_.begin(f.sequence,f.driver_us,f.received_us,now,history.epoch());
            using G=FrameReferenceGate::Status;
            if(!gate_.hasReference()) bank_.clear();
            if(plan.status!=G::seed && plan.status!=G::candidate)return;
            SadImage image={data,bytes,160,120,160};
            const bool layout=image.valid() && bytes==19200;
            bool observed=false;
            if(layout && plan.status==G::candidate){
                typename History::Pair pair{};
                Quat q0{},q1{};
                RotationPrediction rotation;
                if(history.pair(plan.refStamp,plan.stamp,plan.epoch,pair) &&
                   History::interpolate(pair.first,pair.t0,q0) &&
                   History::interpolate(pair.second,pair.t1,q1) &&
                   rotation.build(q0,q1,cal.ci,cal.fx,cal.fy,cal.cx,cal.cy)){
                    HaloPrediction predictions[16]={};
                    for(unsigned i=0;i<16;++i){
                        const auto* s=bank_.slot(i);
                        if(s)predictions[i].valid=rotation.patch(s->x,s->y,160,120,predictions[i].x,predictions[i].y);
                    }
                    HaloBatch batch{};
                    bank_.track(image,predictions,batch);
                    obs={};
                    obs.seq=plan.seq;obs.stamp=plan.stamp;obs.refStamp=plan.refStamp;obs.epoch=plan.epoch;
                    obs.candidates=batch.candidates;obs.retries=batch.retries;
                    for(unsigned i=0;i<16;++i){
                        const auto* s=bank_.slot(i);
                        const auto& t=batch.points[i];
                        if(s && t.status==HaloStatus::ok){
                            obs.matches[obs.count++]={int16_t(s->x),int16_t(s->y),
                                int16_t(t.forward.x),int16_t(t.forward.y),t.forward.best};
                        }
                    }
                    observed=obs.count!=0;
                }
            }
            // Only after old coordinates have been copied into the value record.
            bank_.clear();
            bool captured=layout;
            if(layout)for(unsigned i=0;i<16;++i){
                if(!bank_.capture(i,image,points[i].x,points[i].y)){captured=false;break;}
            }
            const auto finishTime=clock();
            eligible=gate_.finish(plan.seq,captured,observed,finishTime,history.epoch());
            if(!gate_.hasReference())bank_.clear();
            else status=plan.status==G::seed?Status::seed:Status::no_observation;
        });
        if(eligible){
            // Sample clock outside critical section; actual downstream use must
            // recheck age and epoch. This is not an atomic wall-clock guarantee.
            const auto now=clock();
            history.withCurrent(obs.epoch,[&]{
                if(gate_.publish(obs.seq,now,obs.epoch)){
                    publish(obs);
                    status=Status::candidate;
                }
            });
        }
        return status;
    }
private:
    FrameReferenceGate gate_;
    PatchHaloTracker bank_;
};
} // namespace ase
