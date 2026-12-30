#pragma once
#include <cstdint>
#include <limits>
namespace ase {
// Metadata-only candidate. One worker per channel, one paired consumer.
// Caller must release its lease before finish, even on failure. No throwing
// callbacks/task deletion. Clock is monotonic, nonblocking, same domain as stamp.
template<class Lock> class PoseVisualGroup {
    struct Guard { Lock& l; explicit Guard(Lock& x):l(x){l.lock();} ~Guard(){l.unlock();} Guard(const Guard&)=delete; };
public:
    struct Ticket { const PoseVisualGroup* owner=nullptr; uint64_t id=0, gen=0, deadline=0; unsigned ch=2; };
    struct Result { uint64_t seq=0, stamp=0, finish=0, deadline=0, gen=0; uint32_t value=0; };
    struct Pair { Result a,b; const PoseVisualGroup* owner=nullptr; };
private:
    Lock lock_{};
    Ticket active_[2]{};
    Result latest_[2]{};
    uint64_t gen_=1, serial_=0, consumed_=0;
    bool stopped_=false;
    static bool fresh(uint64_t now,uint64_t stamp,uint64_t age){return now>=stamp&&now-stamp<age;}
    bool eligible(uint64_t now,uint64_t age,uint64_t deadline) const {
        const auto& a=latest_[0];const auto& b=latest_[1];
        return !stopped_&&a.seq>consumed_&&a.seq==b.seq&&a.stamp==b.stamp&&
            a.gen==gen_&&b.gen==gen_&&now>=a.finish&&now>=b.finish&&
            now<a.deadline&&now<b.deadline&&now<deadline&&fresh(now,a.stamp,age);
    }
public:
    template<class Clock> Ticket begin(unsigned ch,Clock& clock,uint64_t deadline,uint64_t budget){
        Guard g(lock_);const auto now=clock();
        if(ch>=2||stopped_||active_[ch].id||now>=deadline||budget>=deadline-now)return {};
        if(serial_==std::numeric_limits<uint64_t>::max()){stopped_=true;return {};}
        Ticket t;t.owner=this;t.id=++serial_;t.gen=gen_;t.deadline=deadline;t.ch=ch;active_[ch]=t;return t;
    }
    // Must be called after lease release. Invalid/duplicate ticket cannot retire another worker.
    template<class Clock> bool finish(const Ticket& t,Clock& clock,uint64_t age,uint64_t seq,uint64_t stamp,uint32_t value,bool ok){
        Guard g(lock_);if(t.owner!=this||t.ch>=2||!t.id)return false;
        auto& live=active_[t.ch];
        if(t.id!=live.id||t.gen!=live.gen||t.deadline!=live.deadline)return false;
        const auto now=clock();live=Ticket{};auto& r=latest_[t.ch];
        if(stopped_||t.gen!=gen_||!ok||!seq||now>=t.deadline||!fresh(now,stamp,age)||
           (r.gen==gen_&&seq<=r.seq))return false;
        r.seq=seq;r.stamp=stamp;r.finish=now;r.deadline=t.deadline;r.gen=gen_;r.value=value;return true;
    }
    void invalidate(){Guard g(lock_);latest_[0]=Result{};latest_[1]=Result{};consumed_=0;
        if(gen_==std::numeric_limits<uint64_t>::max())stopped_=true;else ++gen_;}
    void stop(){Guard g(lock_);stopped_=true;}
    bool retired(){Guard g(lock_);return stopped_&&!active_[0].id&&!active_[1].id;}
    template<class Clock> bool snapshot(Clock& clock,uint64_t age,uint64_t deadline,Pair& out){
        Guard g(lock_);if(!eligible(clock(),age,deadline))return false;
        out.a=latest_[0];out.b=latest_[1];out.owner=this;return true;
    }
    // Reauthorize exact snapshot; one use per sequence per generation. The
    // output copy is the linearized metadata effect, not a physical actuation.
    template<class Clock> bool consume(const Pair& p,Clock& clock,uint64_t age,uint64_t deadline,Pair& out){
        Guard g(lock_);if(p.owner!=this||!eligible(clock(),age,deadline)||p.a.gen!=gen_||p.b.gen!=gen_||
            p.a.seq!=latest_[0].seq||p.b.seq!=latest_[1].seq||
            p.a.stamp!=latest_[0].stamp||p.b.stamp!=latest_[1].stamp)return false;
        out.a=latest_[0];out.b=latest_[1];out.owner=this;consumed_=out.a.seq;return true;
    }
};
} // namespace ase
