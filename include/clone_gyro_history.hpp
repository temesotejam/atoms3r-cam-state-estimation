#pragma once
#include <cmath>
#include <cstdint>
namespace ase {
// Single owner only. Input in rad/s, calibrated monotonic microseconds.
// discontinuity=true means the interval ending at this sample is unusable.
// Producer must mark FIFO losses or reset epoch on unknown discontinuities.
enum class GyroHistoryStatus { ok, epoch, time, count, stale, wait, gap, sample, apply_failed };
struct GyroHistoryResult { GyroHistoryStatus status; uint64_t reached; };
struct GyroHistoryPreflight { GyroHistoryStatus status; unsigned intervals; };
class CloneGyroHistory {
    struct Sample { uint64_t t; float w[3]; bool broken; };
    Sample data_[16]{};
    uint64_t epoch_=0;
    unsigned head_=0,count_=0;
    const Sample& at(unsigned i) const { return data_[(head_+i)%16]; }
    template<class Apply>
    GyroHistoryResult walk(uint64_t start,uint64_t end,uint64_t maxGap,Apply& apply) const {
        uint64_t reached=start;
        for(unsigned i=1;i<count_&&reached<end;++i){
            const Sample& a=at(i-1); const Sample& b=at(i);
            const uint64_t lo=start>a.t?start:a.t, hi=end<b.t?end:b.t;
            if(hi<=lo)continue;
            const uint64_t gap=b.t-a.t;
            if(lo!=reached||b.broken||gap>maxGap)return {GyroHistoryStatus::gap,reached};
            const float alpha=float((lo-a.t)+(hi-a.t))/(2.f*float(gap));
            float w[3];
            for(unsigned j=0;j<3;++j){
                w[j]=(1.f-alpha)*a.w[j]+alpha*b.w[j];
                if(!std::isfinite(w[j]))return {GyroHistoryStatus::sample,reached};
            }
            if(!apply(lo,hi,w))return {GyroHistoryStatus::apply_failed,reached};
            reached=hi;
        }
        return {reached==end?GyroHistoryStatus::ok:GyroHistoryStatus::gap,reached};
    }
    GyroHistoryStatus rangeStatus(uint64_t epoch,uint64_t start,uint64_t end,uint64_t maxGap) const {
        using S=GyroHistoryStatus;
        if(!epoch_||epoch!=epoch_)return S::epoch;
        if(!start||end<start||!maxGap||maxGap>20000)return S::time;
        if(count_<2)return S::count;
        if(start<at(0).t)return S::stale;
        if(end>at(count_-1).t)return S::wait;
        return S::ok;
    }
public:
    bool reset(uint64_t epoch){
        if(!epoch||epoch<=epoch_)return false;
        epoch_=epoch;head_=count_=0;return true;
    }
    bool push(uint64_t epoch,uint64_t t,float x,float y,float z,bool discontinuity=false){
        if(!epoch_||epoch!=epoch_||!t||(count_&&t<=at(count_-1).t)||
           !std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return false;
        const unsigned slot=(head_+count_)%16;
        data_[slot]={t,{x,y,z},discontinuity};
        if(count_==16)head_=(head_+1)%16;else ++count_;
        return true;
    }
    // Single-owner snapshot of the newest accepted real sample. Never wall time.
    // Match advance()'s minimum coverage rule, even for a zero-length replay.
    GyroHistoryStatus latestTime(uint64_t epoch,uint64_t& stamp) const {
        if(!epoch_||epoch!=epoch_)return GyroHistoryStatus::epoch;
        if(count_<2)return GyroHistoryStatus::count;
        stamp=at(count_-1).t;
        return GyroHistoryStatus::ok;
    }
    // Exact callback count for a successful replay, including partial intervals.
    // One walk, same numeric/coverage checks as advance(). Failure returns zero.
    // Not a reservation or reusable authorization: same owner must revalidate.
    GyroHistoryPreflight preflight(uint64_t epoch,uint64_t start,uint64_t end,uint64_t maxGap) const {
        using S=GyroHistoryStatus;
        const auto range=rangeStatus(epoch,start,end,maxGap);
        if(range!=S::ok)return {range,0};
        unsigned n=0;
        auto count=[&](uint64_t,uint64_t,const float (&)[3]){++n;return true;};
        const auto pre=walk(start,end,maxGap,count);
        return {pre.status,pre.status==S::ok?n:0u};
    }
    // Callback must not mutate history; false means its interval was NOT committed.
    // Preflight rejects all coverage errors before invoking callback; an apply
    // failure can leave a committed prefix, reported via reached. No rollback.
    template<class Apply>
    GyroHistoryResult advance(uint64_t epoch,uint64_t start,uint64_t end,uint64_t maxGap,Apply apply) const {
        using S=GyroHistoryStatus;
        const auto range=rangeStatus(epoch,start,end,maxGap);
        if(range!=S::ok)return {range,start};
        auto noop=[](uint64_t,uint64_t,const float (&)[3]){return true;};
        const auto pre=walk(start,end,maxGap,noop);
        if(pre.status!=S::ok)return {pre.status,start};
        return walk(start,end,maxGap,apply);
    }
};
} // namespace ase
