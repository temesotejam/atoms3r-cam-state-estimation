#pragma once
#include <cstdint>
#include "clone_joseph_update.hpp"
namespace ase {
// Fixed storage; caller owns active dimension and nominal poses. Single owner.
inline void clearInactive(CloneCovariance& p,unsigned n){
    for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)
        if(i>=n||j>=n)p.p[i][j]=0;
}
inline bool augmentClone(CloneCovariance& p,unsigned n){
    if(n!=6&&n!=9)return false;
    for(unsigned i=0;i<n;++i)for(unsigned j=0;j<3;++j){
        p.p[i][n+j]=p.p[i][j];p.p[n+j][i]=p.p[j][i];
    }
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)p.p[n+i][n+j]=p.p[i][j];
    clearInactive(p,n+3);return true;
}
inline void promoteObservation(CloneCovariance& p){
    for(unsigned i=0;i<6;++i)for(unsigned j=0;j<3;++j){
        p.p[i][6+j]=p.p[i][9+j];p.p[6+j][i]=p.p[9+j][i];
    }
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)p.p[6+i][6+j]=p.p[9+i][9+j];
    clearInactive(p,9);
}
struct CloneTicket { uint64_t epoch,seq,stamp,refSeq,refStamp,revision,cal; };
enum class CloneBegin { reject, seed, pair };
enum class CloneFinish { unmatched, invalidate, seed, skip, eligible };
// finish is a metadata decision, not a fusion commit. On eligible the owner
// must run Joseph and inject nominal states BEFORE selecting live clone blocks.
// A seed retains its slot 6..8; a pair promotes slot 9..11 even on gate rejection.
class CloneLifecycle {
    uint64_t epoch_=0,time_=0,lastSeq_=0,refSeq_=0,refStamp_=0,refCal_=0;
    CloneTicket pending_{};
public:
    // Drop the logical reference and pending clone without resetting time or sequence.
    // The transport must independently drain the old worker before any reissue.
    void discardVisual(){refSeq_=refStamp_=refCal_=0;pending_={};}
    bool advance(uint64_t t){if(t<time_)return false;time_=t;return true;}
    bool reset(uint64_t e){if(e<=epoch_)return false;epoch_=e;refSeq_=refStamp_=refCal_=0;pending_={};return true;}
    CloneBegin begin(uint64_t e,uint64_t seq,uint64_t stamp,uint64_t revision,uint64_t cal,CloneTicket& out){
        if(!epoch_||e!=epoch_||pending_.seq||seq<=lastSeq_||!stamp||stamp!=time_||(refSeq_&&stamp<=refStamp_))return CloneBegin::reject;
        // Conservative on calibration change: reseed, do not reuse old bank.
        const bool pair=refSeq_&&stamp-refStamp_<=140000&&cal==refCal_;
        if(!pair)refSeq_=refStamp_=refCal_=0;
        lastSeq_=seq;pending_={e,seq,stamp,refSeq_,refStamp_,revision,cal};out=pending_;
        return pair?CloneBegin::pair:CloneBegin::seed;
    }
    CloneFinish finish(const CloneTicket& t,bool captured,bool usable,uint64_t bankSeq,uint64_t revision,uint64_t cal,uint64_t maxInputAge=50000,uint64_t maxResultAge=50000){
        const CloneTicket p=pending_;
        if(!p.seq||t.epoch!=p.epoch||t.seq!=p.seq)return CloneFinish::unmatched;
        pending_={};
        const uint64_t age=time_-p.stamp;
        if(!captured||bankSeq!=p.seq||age>maxInputAge||cal!=p.cal){refSeq_=refStamp_=refCal_=0;return CloneFinish::invalidate;}
        const bool match=t.stamp==p.stamp&&t.refSeq==p.refSeq&&t.refStamp==p.refStamp&&t.revision==p.revision&&t.cal==p.cal;
        refSeq_=p.seq;refStamp_=p.stamp;refCal_=p.cal;
        if(!p.refSeq)return CloneFinish::seed;
        return match&&usable&&revision==p.revision&&age<=maxResultAge?CloneFinish::eligible:CloneFinish::skip;
    }
    uint64_t epoch()const{return epoch_;}
    uint64_t time()const{return time_;}
    uint64_t referenceSeq()const{return refSeq_;}
};
} // namespace ase
