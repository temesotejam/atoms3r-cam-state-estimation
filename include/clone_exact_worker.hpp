#pragma once
#include "clone_owner_transaction.hpp"
#include "clone_pose_projection.hpp"
#include "patch_halo_tracker.hpp"
#include "grid_feature_selector.hpp"
#include "timed_visual_candidate.hpp"

namespace ase {
// Worker-only comparison path. Replaces (not duplicates) the diagnostic bank.
// No lease or pointer survives process(). Caller sends ACK only after return,
// retains identical ACK on queue failure, and does not re-run this method.
// Current contract: ticket.stamp equals pool driver_us (uncalibrated).
// The caller must supply immutable intrinsics for the named calibration;
// a future time-offset model needs a separate raw capture stamp in the request.
class CloneExactWorker {
    PatchHaloTracker bank_;
    uint64_t seq_=0,stamp_=0,epoch_=0,cal_=0;
    void invalidate(){bank_.clear();seq_=stamp_=epoch_=cal_=0;}
public:
    struct Calibration { uint64_t id; float fx,fy,cx,cy; };
    template<class Pool>
    CloneOwnerReply process(Pool& pool,unsigned client,const CloneVisualSnapshot& snap,
                             const Calibration& cal,VisualQrScratch& scratch){
        CloneOwnerReply reply{};
        reply.ticket=snap.ticket;
        const auto& t=snap.ticket;
        if(!t.epoch||!t.seq||!t.stamp||t.cal!=cal.id||
           !(cal.fx>=1&&cal.fx<=4096&&cal.fy>=1&&cal.fy<=4096)||
           !std::isfinite(cal.cx)||!std::isfinite(cal.cy)||
           !cloneVisualRotationValid(snap.linearization.c)){
            invalidate();return reply;
        }
        RotationPrediction prediction;
        const bool pair=t.refSeq!=0;
        if(pair){
            if(seq_!=t.refSeq||stamp_!=t.refStamp||epoch_!=t.epoch||cal_!=t.cal||
               t.seq<=t.refSeq||t.stamp<=t.refStamp||t.stamp-t.refStamp>140000||
               !cloneBuildSnapshotPrediction(snap.linearization,cal.fx,cal.fy,cal.cx,cal.cy,prediction)){
                invalidate();return reply;
            }
        }else if(t.refStamp){invalidate();return reply;}
        RotationMapInput in{};
        in.refStamp=t.refStamp;in.stamp=t.stamp;in.epoch=t.epoch;
        in.fx=cal.fx;in.fy=cal.fy;in.cx=cal.cx;in.cy=cal.cy;
        const bool leased=pool.readExact(client,t.seq,t.stamp,
            [&](const uint8_t* data,std::size_t bytes,const typename Pool::Frame& f){
                const SadImage image={data,bytes,160,120,160};
                if(!image.valid()||bytes!=19200||f.sequence!=t.seq||
                   f.driver_us!=t.stamp||f.received_us<f.driver_us)return;
                if(pair){
                    HaloPrediction pred[16]={};
                    float u[16]={},v[16]={};
                    for(unsigned i=0;i<16;++i){
                        const auto* s=bank_.slot(i);
                        if(s)pred[i].valid=prediction.patch(s->x,s->y,160,120,
                            pred[i].x,pred[i].y,&u[i],&v[i]);
                    }
                    HaloBatch batch{};
                    bank_.track(image,pred,batch);
                    for(unsigned i=0;i<16;++i){
                        const auto& m=batch.points[i];
                        if(m.status==HaloStatus::ok)
                            in.points[in.count++]={u[i],v[i],m.forward.x+3.5f,m.forward.y+3.5f};
                    }
                }
                // Old pixels no longer needed; select/copy new reference in
                // the same lease. Partial nonempty grid follows baseline policy.
                const auto selected=selectGridFeatures(image);
                reply.captured=captureGridFeatures(bank_,image,selected);
            });
        if(!leased||!reply.captured){invalidate();reply.captured=false;return reply;}
        seq_=t.seq;stamp_=t.stamp;epoch_=t.epoch;cal_=t.cal;reply.bankSeq=t.seq;
        // QR uses only copied coordinates, after the RAII image lease ended.
        if(pair){
            const auto q=visualCandidate(in,scratch);
            if(q.status==VisualCandidateStatus::candidate&&q.qr.rank>=1&&q.qr.rank<=3){
                reply.rank=q.qr.rank;
                for(unsigned i=0;i<3;++i)for(unsigned j=0;j<4;++j)reply.row[i][j]=q.qr.row[i][j];
                reply.usable=true;
            }
        }
        return reply;
    }
};
} // namespace ase
