#pragma once
#include <cstdint>
namespace ase {
// Single serialized owner, fixed clock/calibration epoch. No worker calls directly.
// External owner must drain leases before close and serialize hard veto/pose update.
class PoseVisualRetryLedger {
public:
    enum class Outcome { applied, not_applied, unknown };
    enum class Work { success, transient, quality };
    struct Ticket { uint64_t window=0, seq=0; unsigned ch=2, attempt=0; };
private:
    uint64_t window_=0, seq_=0, stamp_=0, applied_=0, appliedStamp_=0, end_=0, age_=0;
    uint8_t attempts_[2]{}, active_=0, good_=0;
    bool open_=false, pending_=false, terminal_=false, issued_=false;
    static bool fresh(uint64_t now,uint64_t stamp,uint64_t end,uint64_t age,uint64_t budget=0) {
        return now>=stamp && now<end && now-stamp<age && budget<end-now && budget<age-(now-stamp);
    }
public:
    bool open(uint64_t w,uint64_t s,uint64_t stamp,uint64_t now,uint64_t end,uint64_t age) {
        if(open_||pending_||active_||w<=window_||s==0||s<seq_||s<=applied_||!fresh(now,stamp,end,age))return false;
        if(s==seq_ && (stamp!=stamp_||terminal_||attempts_[0]>=2||attempts_[1]>=2))return false;
        if(s>seq_){if(stamp<stamp_)return false;seq_=s;stamp_=stamp;attempts_[0]=attempts_[1]=0;terminal_=false;}
        window_=w;end_=end;age_=age;open_=true;issued_=false;good_=0;return true;
    }
    Ticket reserve(unsigned ch,bool permit,uint64_t now,uint64_t end,uint64_t age,uint64_t budget) {
        if(end!=end_||age!=age_||ch>=2||!open_||!permit||terminal_||issued_||attempts_[ch]>=2||!fresh(now,stamp_,end,age,budget))return {};
        const unsigned bit=1u<<ch;if((active_|good_)&bit)return {};
        active_|=bit;Ticket t;t.window=window_;t.seq=seq_;t.ch=ch;t.attempt=++attempts_[ch];return t;
    }
    bool finish(Ticket t,Work outcome) {
        if(t.ch>=2||!open_||t.window!=window_||t.seq!=seq_||t.attempt!=attempts_[t.ch])return false;
        const unsigned bit=1u<<t.ch;if(!(active_&bit))return false;
        active_&=~bit;if(outcome==Work::quality)terminal_=true;
        if(outcome==Work::success)good_|=bit;
        return true;
    }
    bool beginApply(bool permit,uint64_t now,uint64_t end,uint64_t age) {
        if(end!=end_||age!=age_||!open_||!permit||terminal_||issued_||active_||good_!=3||!fresh(now,stamp_,end,age))return false;
        issued_=pending_=true;return true;
    }
    bool ack(uint64_t w,uint64_t s,Outcome outcome) {
        if(!pending_||w!=window_||s!=seq_)return false;
        pending_=false;
        if(outcome==Outcome::applied){applied_=seq_;appliedStamp_=stamp_;terminal_=true;}
        if(outcome==Outcome::unknown)terminal_=true;
        return true;
    }
    bool close(){if(!open_||active_||pending_)return false;open_=false;good_=0;return true;}
    uint64_t lastApplied() const{return applied_;}
    uint64_t lastAppliedStamp() const{return appliedStamp_;}
};
} // namespace ase
