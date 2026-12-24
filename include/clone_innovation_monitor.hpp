#pragma once
#include "clone_visual_commit.hpp"
#include "clone_innovation_axes.hpp"
#include "clone_innovation_lag.hpp"
#include <limits>
namespace ase {
// Single owner, diagnostic-only. All external IDs remain 64 bit.
// mode identifies normalization/axes/processing convention; reset explicitly
// at a change, after reading the previous summary. No implicit window merge.
class CloneInnovationMonitor {
    clone_lag::Lag pre_[3], accepted_[3];
    uint64_t epoch_=0, cal_=0, mode_=0, seq_=0, stamp_=0;
    bool ready_=false;
    void cut(){
        for(unsigned a=0;a<3;++a){pre_[a].breakChain();accepted_[a].breakChain();}
    }
    bool fresh(const CloneTicket& t)const{
        return ready_&&t.epoch==epoch_&&t.cal==cal_&&t.seq>seq_&&t.stamp>stamp_;
    }
public:
    // Invalid configuration leaves old summary intact. Preserve watermark
    // across a window reset in the same epoch to reject replayed completions.
    bool reset(uint64_t epoch,uint64_t cal,uint64_t mode,uint32_t period,uint32_t tol){
        if(!epoch||!period||tol>=period||(ready_&&epoch<epoch_))return false;
        if(epoch!=epoch_){seq_=0;stamp_=0;}
        epoch_=epoch;cal_=cal;mode_=mode;ready_=true;
        for(unsigned a=0;a<3;++a){
            // Private constants are safe: external full-width IDs are checked
            // here and each Lag instance is cleared at every block reset.
            pre_[a].reset(1,a+1,period,tol);
            accepted_[a].reset(1,a+4,period,tol);
        }
        return true;
    }
    // Caller supplies authoritative completed seed, not a worker message.
    // Failed seeds also break the chain. A duplicate seed does nothing.
    bool seed(const CloneTicket& t,uint64_t mode){
        if(mode!=mode_||!fresh(t)||t.refSeq||t.refStamp)return false;
        cut();seq_=t.seq;stamp_=t.stamp;return true;
    }
    // t is the OWNER's pending ticket, not the untrusted returned ticket.
    // Call only after finish; unmatched/invariant are not completions.
    bool complete(const CloneTicket& t,uint64_t mode,CloneVisualCommit status,
                  const ClonePairInnovationDiagnostic& d){
        if(status!=CloneVisualCommit::accepted&&status!=CloneVisualCommit::skipped&&
           status!=CloneVisualCommit::invalidated)return false;
        if(mode!=mode_||!fresh(t)||!t.refSeq||!t.refStamp||
           t.refSeq>=t.seq||t.refStamp>=t.stamp)return false;
        // Same timestamps alone do not establish shared-frame identity.
        if(t.refSeq!=seq_||t.refStamp!=stamp_)cut();
        seq_=t.seq;stamp_=t.stamp;
        InnovationAxes axes{};
        if(status!=CloneVisualCommit::invalidated&&d.innovation.rank&&cloneSameTicket(t,d.ticket))
            axes=cloneInnovationAxes(d.b,d.innovation.s,d.innovation.z,d.innovation.rank);
        const float missing=std::numeric_limits<float>::quiet_NaN();
        for(unsigned a=0;a<3;++a){
            const bool valid=(axes.mask&(1u<<a))!=0;
            pre_[a].push(1,a+1,t.refStamp,t.stamp,valid?axes.z[a]:missing);
            accepted_[a].push(1,a+4,t.refStamp,t.stamp,
                valid&&status==CloneVisualCommit::accepted?axes.z[a]:missing);
        }
        return true;
    }
    unsigned count(unsigned axis,bool accepted)const{
        return axis<3?(accepted?accepted_[axis]:pre_[axis]).count():0;
    }
    bool rho(unsigned axis,bool accepted,float& out)const{
        return axis<3&&(accepted?accepted_[axis]:pre_[axis]).rho(out);
    }
};
} // namespace ase
