#pragma once
#include "tilt.hpp"
#include "clone_lifecycle.hpp"
#include "clone_visual_jacobian.hpp"
namespace ase {
// Single owner. Freeze ticket and exact D/C used by the worker at pair begin;
// the worker returns ticket + QR rows, never authoritative D/C. Caller verifies
// bank ownership, clone/camera timestamps and actual linearization at capture.
struct CloneVisualSnapshot { CloneTicket ticket; CloneVisualLinearization linearization; };
struct CloneVisualNominal { Quat current, reference, observation; Vec3 bias; };
enum class CloneVisualCommit { unmatched, invariant, invalidated, skipped, accepted };
// Single-owner, per-call output. rank==0 means no valid pre-gate sample.
// B is in the observation-camera tangent basis of the exact QR rows.
// A nonzero rank is diagnostic availability, not fusion acceptance.
struct ClonePairInnovationDiagnostic {
    CloneTicket ticket;
    CloneInnovationSnapshot innovation;
    float b[3][3];
};
inline bool cloneSameTicket(const CloneTicket& a,const CloneTicket& b){
    return a.epoch==b.epoch&&a.seq==b.seq&&a.stamp==b.stamp&&a.refSeq==b.refSeq&&
        a.refStamp==b.refStamp&&a.revision==b.revision&&a.cal==b.cal;
}
inline bool cloneVisualInject(Quat q,const float* d,Quat& out){
    const float n=q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z;
    const float t=d[0]*d[0]+d[1]*d[1]+d[2]*d[2];
    if(!(n>=.99f&&n<=1.01f&&t<=.25f))return false;
    const float c=1+t*(-1.f/8+t*(1.f/384-t/46080));
    const float s=.5f+t*(-1.f/48+t*(1.f/3840-t/645120));
    const float x=s*d[0],y=s*d[1],z=s*d[2];
    Quat v={q.w*c-q.x*x-q.y*y-q.z*z,q.w*x+q.x*c+q.y*z-q.z*y,
        q.w*y-q.x*z+q.y*c+q.z*x,q.w*z+q.x*y-q.y*x+q.z*c};
    if(!normalize(v))return false;
    out=v;return true;
}
// Pair completion only (seed is handled by caller). Prior nominal and P must
// already be valid; caller must recover on broken owner invariants. No publish inside call.
// Rejected observation still promotes a valid new bank; invalid bank drops both
// clones. Unmatched/invariant leave owner state untouched. Scratch is disposable.
// Revision denotes changes to clone linearization, not ordinary IMU propagation.
inline CloneVisualCommit finishClonePairAtomicImpl(CloneVisualNominal& m,CloneCovariance& p,
    unsigned& n,CloneLifecycle& clock,uint64_t& revision,uint64_t cal,
    const CloneVisualSnapshot& snap,const CloneTicket& returned,bool captured,bool usable,
    uint64_t bankSeq,const float (&row)[3][4],unsigned rank,float gate,float maxAngle,
    float maxBiasDelta,CloneUpdateScratch& scratch,CloneCorrection& result,
    ClonePairInnovationDiagnostic* diagnostic,
    uint64_t maxInputAge,uint64_t maxResultAge){
    using S=CloneVisualCommit;
    // Clear even on unmatched/invariant; never return a stale sample.
    // Unmatched results must NOT be fed into the owner's time-series statistics.
    if(diagnostic)*diagnostic=ClonePairInnovationDiagnostic{};
    CloneLifecycle next=clock;
    const auto f=next.finish(returned,captured,usable&&cloneSameTicket(snap.ticket,returned),
        bankSeq,revision,cal,maxInputAge,maxResultAge);
    if(f==CloneFinish::unmatched)return S::unmatched;
    if(n!=12||!snap.ticket.refSeq||f==CloneFinish::seed)return S::invariant;
    if(f==CloneFinish::invalidate){
        clearInactive(p,6);m.reference=m.observation={1,0,0,0};n=6;clock=next;
        return S::invalidated;
    }
    CloneVisualNominal candidate=m;
    CloneVisualRows rows{};
    bool accept=false;
    if(f==CloneFinish::eligible&&revision!=UINT64_MAX&&std::isfinite(maxBiasDelta)&&maxBiasDelta>0&&
       cloneVisualRows(snap.linearization,row,rank,rows)){
        const auto update=diagnostic?
            cloneJosephUpdateWithDiagnostic(p,rows.h,rows.z,rows.rank,gate,maxAngle,scratch,result,
                &diagnostic->innovation):
            cloneJosephUpdate(p,rows.h,rows.z,rows.rank,gate,maxAngle,scratch,result);
        if(diagnostic){
            if(diagnostic->innovation.rank){
                diagnostic->ticket=snap.ticket;
                for(unsigned i=0;i<rows.rank;++i)for(unsigned j=0;j<3;++j)
                    diagnostic->b[i][j]=row[i][j];
            }else *diagnostic=ClonePairInnovationDiagnostic{};
        }
        if(update==CloneUpdateStatus::accepted){
            const float* d=result.dx;
            candidate.bias={m.bias.x+d[3],m.bias.y+d[4],m.bias.z+d[5]};
            const float db=d[3]*d[3]+d[4]*d[4]+d[5]*d[5];
            accept=finite(m.bias)&&finite(candidate.bias)&&std::isfinite(db)&&std::sqrt(db)<=maxBiasDelta&&
                cloneVisualInject(m.current,d,candidate.current)&&
                cloneVisualInject(m.reference,d+6,candidate.reference)&&
                cloneVisualInject(m.observation,d+9,candidate.observation);
        }
    }
    // No fallible work after this point. Marginalize only after reset/injection.
    if(accept){m=candidate;p=result.covariance;++revision;}
    promoteObservation(p);m.reference=m.observation;m.observation={1,0,0,0};
    n=9;clock=next;
    return accept?S::accepted:S::skipped;
}

// Preserve the baseline API and function type (including default ages).
inline CloneVisualCommit finishClonePairAtomic(CloneVisualNominal& m,CloneCovariance& p,
    unsigned& n,CloneLifecycle& clock,uint64_t& revision,uint64_t cal,
    const CloneVisualSnapshot& snap,const CloneTicket& returned,bool captured,bool usable,
    uint64_t bankSeq,const float (&row)[3][4],unsigned rank,float gate,float maxAngle,
    float maxBiasDelta,CloneUpdateScratch& scratch,CloneCorrection& result,
    uint64_t maxInputAge=50000,uint64_t maxResultAge=50000){
    return finishClonePairAtomicImpl(m,p,n,clock,revision,cal,snap,returned,captured,usable,
        bankSeq,row,rank,gate,maxAngle,maxBiasDelta,scratch,result,nullptr,maxInputAge,maxResultAge);
}
// Optional diagnostic API: output lifetime and serialization belong to the owner.
// No queue, no logging, no independent re-evaluation of the measurement.
inline CloneVisualCommit finishClonePairAtomicWithDiagnostic(CloneVisualNominal& m,CloneCovariance& p,
    unsigned& n,CloneLifecycle& clock,uint64_t& revision,uint64_t cal,
    const CloneVisualSnapshot& snap,const CloneTicket& returned,bool captured,bool usable,
    uint64_t bankSeq,const float (&row)[3][4],unsigned rank,float gate,float maxAngle,
    float maxBiasDelta,CloneUpdateScratch& scratch,CloneCorrection& result,
    ClonePairInnovationDiagnostic& diagnostic,
    uint64_t maxInputAge=50000,uint64_t maxResultAge=50000){
    return finishClonePairAtomicImpl(m,p,n,clock,revision,cal,snap,returned,captured,usable,
        bankSeq,row,rank,gate,maxAngle,maxBiasDelta,scratch,result,&diagnostic,maxInputAge,maxResultAge);
}
} // namespace ase
