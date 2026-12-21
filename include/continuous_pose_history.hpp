#pragma once
#include "tilt.hpp"
#include <cstddef>
namespace ase {
// Task context only. One writer, common monotonic microsecond clock. Lock must
// supply lock()/unlock() and inter-core ordering. No concurrent destruction.
// Writer submits once after all events at a state time, including rejected
// accel events that advanced state. Explicitly invalidate on estimator reset.
template<std::size_t N, class Lock> class ContinuousPoseHistory {
    static_assert(N>=2,"at least two samples");
public:
    struct Sample { uint64_t t; Quat q; };
    struct Bracket { Sample a,b; };
    struct Pair { uint64_t epoch,t0,t1; Bracket first,second; };
    enum class Push { stored, bad_time, unusable, wait_gyro };
    explicit ContinuousPoseHistory(uint64_t stateGap=10000,uint64_t gyroGap=10000,
                                   uint64_t gyroAge=10000)
        : sg_(stateGap),gg_(gyroGap),ga_(gyroAge) {}
    Push push(uint64_t t,uint64_t g,Quat q,bool valid=true) {
        const bool usable=valid&&unit(q);
        Guard guard(lock_);
        if(g>t||(seen_&&(t<=lastT_||g<lastG_)))return Push::bad_time;
        const bool gap=seen_&&(t-lastT_>sg_||g-lastG_>gg_);
        seen_=true;lastT_=t;lastG_=g;
        if(!usable||!sg_||!gg_||!ga_||t-g>ga_){clear();return Push::unusable;}
        if(count_&&(gap||std::fabs(dot(at(count_-1).q,q))<0.965925826f))clear();
        if(!count_&&g!=t)return Push::wait_gyro;
        if(!count_)++epoch_;
        slots_[next_]={t,q};next_=(next_+1)%N;if(count_<N)++count_;
        return Push::stored;
    }
    void invalidate(){Guard guard(lock_);clear();}
    void resetClock(){Guard guard(lock_);clear();seen_=false;}
    uint64_t epoch(){Guard guard(lock_);return count_?epoch_:0;}
    // Conservative: no publication from a virtual tail until a real gyro
    // at/after t1 confirms that the intervening real-gyro gap was acceptable.
    bool pair(uint64_t t0,uint64_t t1,uint64_t referenceEpoch,Pair& out) {
        Guard guard(lock_);
        if(!count_||!referenceEpoch||referenceEpoch!=epoch_||t0>=t1||t1>lastG_)return false;
        Pair p{};p.epoch=epoch_;p.t0=t0;p.t1=t1;
        if(!bracket(t0,p.first)||!bracket(t1,p.second))return false;
        out=p;return true;
    }
    // Only a bounded, nonblocking mailbox copy or equivalent may run here.
    // No nested locks, OS calls, logging, image processing, or retained references.
    // Delayed consumers must recheck epoch under this gate before using results.
    template<class Fn> bool withCurrent(uint64_t epoch,Fn fn) {
        Guard guard(lock_);
        if(!count_||!epoch||epoch!=epoch_)return false;
        fn();return true;
    }
    static bool interpolate(const Bracket& b,uint64_t t,Quat& out) {
        if(t<b.a.t||t>b.b.t)return false;
        if(b.a.t==b.b.t){out=b.a.q;return true;}
        Quat a=b.a.q,c=b.b.q;
        if(dot(a,c)<0)c={-c.w,-c.x,-c.y,-c.z};
        const float k=float(t-b.a.t)/float(b.b.t-b.a.t),j=1-k;
        Quat q={j*a.w+k*c.w,j*a.x+k*c.x,j*a.y+k*c.y,j*a.z+k*c.z};
        if(!unit(q))return false;
        out=q;return true;
    }
private:
    struct Guard {Lock& l;explicit Guard(Lock& v):l(v){l.lock();}~Guard(){l.unlock();}Guard(const Guard&)=delete;};
    static float dot(Quat a,Quat b){return a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z;}
    static bool unit(Quat& q){
        const float n=dot(q,q);
        if(!(n>=0.25f&&n<=4.f))return false;
        const float s=1.f/std::sqrt(n);q={q.w*s,q.x*s,q.y*s,q.z*s};return true;
    }
    const Sample& at(std::size_t i)const{return slots_[(next_+N-count_+i)%N];}
    void clear(){next_=count_=0;}
    bool bracket(uint64_t t,Bracket& b)const {
        if(t<at(0).t||t>at(count_-1).t)return false;
        std::size_t lo=0,hi=count_-1;
        while(lo<hi){const auto m=lo+(hi-lo)/2;if(at(m).t<t)lo=m+1;else hi=m;}
        b.b=at(lo);b.a=b.b.t==t?b.b:at(lo-1);return true;
    }
    Lock lock_{}; Sample slots_[N]={};std::size_t next_=0,count_=0;
    uint64_t epoch_=0,lastT_=0,lastG_=0;const uint64_t sg_,gg_,ga_;bool seen_=false;
};
} // namespace ase
