#pragma once
#include <cstdint>
#include <limits>
namespace ase {
// Experimental metadata-only candidate, one scheduler/consumer and two workers.
// All clock calls are nonblocking, monotonic and in the frame timestamp domain.
// Pool and owner lifetime must cover all calls. Finish only after lease release.
template<class Lock> class PoseVisualWindowRequest {
    struct Guard { Lock& l; explicit Guard(Lock& x):l(x){l.lock();} ~Guard(){l.unlock();} Guard(const Guard&)=delete; };
public:
    struct Ticket { const PoseVisualWindowRequest* owner=nullptr; uint64_t id=0,request=0,seq=0,stamp=0; unsigned ch=2; };
    struct Result { uint64_t finish=0; uint32_t value=0; bool valid=false; };
    struct Pair { uint64_t window=0,request=0,seq=0,stamp=0; Result a,b; };
private:
    Lock lock_{};
    Ticket active_[2]{};
    Result results_[2]{};
    uint64_t window_=0,request_=0,seq_=0,stamp_=0,end_=0,age_=0,serial_=0;
    unsigned attempts_[2]{};
    bool open_=false,used_=false,stopped_=false;
    bool idle() const {return !active_[0].id&&!active_[1].id;}
    bool timeOk(uint64_t now,uint64_t stamp,uint64_t end,uint64_t age,uint64_t budget=0) const {
        return now>=stamp&&now<end&&now-stamp<age&&budget<end-now&&budget<age-(now-stamp);
    }
    uint64_t next(){if(serial_==std::numeric_limits<uint64_t>::max()){stopped_=true;return 0;}return ++serial_;}
    void clearResults(){results_[0]=Result{};results_[1]=Result{};}
public:
    PoseVisualWindowRequest()=default;
    PoseVisualWindowRequest(const PoseVisualWindowRequest&)=delete;
    template<class Clock> bool open(uint64_t window,uint64_t seq,uint64_t stamp,uint64_t end,uint64_t age,Clock& clock){
        Guard g(lock_);const auto now=clock();
        if(stopped_||open_||!idle()||window<=window_||seq<=seq_||!timeOk(now,stamp,end,age))return false;
        const auto id=next();if(!id)return false;
        window_=window;request_=id;seq_=seq;stamp_=stamp;end_=end;age_=age;
        clearResults();attempts_[0]=attempts_[1]=0;used_=false;open_=true;return true;
    }
    template<class Clock> bool retarget(uint64_t window,uint64_t seq,uint64_t stamp,Clock& clock){
        Guard g(lock_);const auto now=clock();
        if(stopped_||!open_||used_||!idle()||window!=window_||seq<=seq_||stamp<stamp_||attempts_[0]>=2||attempts_[1]>=2||!timeOk(now,stamp,end_,age_))return false;
        const auto id=next();if(!id)return false;
        request_=id;seq_=seq;stamp_=stamp;clearResults();return true;
    }
    template<class Clock> Ticket begin(unsigned ch,uint64_t window,Clock& clock,uint64_t budget){
        Guard g(lock_);const auto now=clock();
        if(ch>=2||stopped_||!open_||used_||window!=window_||active_[ch].id||results_[ch].valid||attempts_[ch]>=2||!timeOk(now,stamp_,end_,age_,budget))return {};
        const auto id=next();if(!id)return {};
        Ticket t;t.owner=this;t.id=id;t.request=request_;t.seq=seq_;t.stamp=stamp_;t.ch=ch;
        active_[ch]=t;++attempts_[ch];return t;
    }
    // Pre-work recheck after acquiring an exact lease; no lock spans image work.
    template<class Clock> bool ready(const Ticket& t,Clock& clock,uint64_t budget){
        Guard g(lock_);return matches(t)&&!stopped_&&open_&&t.request==request_&&timeOk(clock(),stamp_,end_,age_,budget);
    }
    template<class Clock> bool finish(const Ticket& t,Clock& clock,uint64_t seq,uint64_t stamp,uint32_t value,bool ok){
        Guard g(lock_);if(!matches(t))return false;
        const auto now=clock();active_[t.ch]=Ticket{};
        if(stopped_||!open_||used_||t.request!=request_||!ok||seq!=seq_||stamp!=stamp_||!timeOk(now,stamp_,end_,age_))return false;
        auto& r=results_[t.ch];r.finish=now;r.value=value;r.valid=true;return true;
    }
    template<class Clock> bool consume(uint64_t window,Clock& clock,Pair& out){
        Guard g(lock_);const auto now=clock();
        if(stopped_||!open_||used_||window!=window_||!results_[0].valid||!results_[1].valid||now<results_[0].finish||now<results_[1].finish||!timeOk(now,stamp_,end_,age_))return false;
        out.window=window_;out.request=request_;out.seq=seq_;out.stamp=stamp_;out.a=results_[0];out.b=results_[1];used_=true;return true;
    }
    // Invalidation closes admission but does not cancel a live lease. New window
    // cannot open until all old workers finish; IDs never reset in this object.
    void close(){Guard g(lock_);open_=false;clearResults();}
    void stop(){Guard g(lock_);stopped_=true;open_=false;clearResults();}
    bool drained(){Guard g(lock_);return idle();}
private:
    bool matches(const Ticket& t) const {
        if(t.owner!=this||t.ch>=2||!t.id)return false;
        const auto& a=active_[t.ch];return a.id==t.id&&a.request==t.request&&a.seq==t.seq&&a.stamp==t.stamp;
    }
};
} // namespace ase
