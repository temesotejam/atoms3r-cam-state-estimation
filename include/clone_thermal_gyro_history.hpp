#pragma once
#include <cmath>
#include <cstdint>
namespace ase {
// Independent candidate; single owner, rad/s, monotonic microseconds.
// observed==0 means no temperature yet: correction must be zero.
struct ThermalBiasSample { uint64_t observed; float b[3]; };
enum class ThermalQuality { none, fresh, stale, missing };
enum class ThermalHistoryStatus { ok, epoch, time, count, stale, wait, gap, sample, apply_failed, temperature };
struct ThermalHistoryResult { ThermalHistoryStatus status; uint64_t reached; ThermalQuality quality; };
class CloneThermalGyroHistory {
    using S=ThermalHistoryStatus;
    using Q=ThermalQuality;
    struct Sample { uint64_t t; ThermalBiasSample thermal; float w[3]; bool broken; };
    Sample data_[16]{};
    uint64_t epoch_=0;
    unsigned head_=0,count_=0;
    const Sample& at(unsigned i) const { return data_[(head_+i)%16]; }
    template<class Apply>
    ThermalHistoryResult walk(uint64_t start,uint64_t end,uint64_t maxGap,uint64_t maxAge,Apply& apply) const {
        uint64_t reached=start; Q quality=Q::none;
        for(unsigned i=1;i<count_&&reached<end;++i){
            const Sample& a=at(i-1); const Sample& b=at(i);
            const uint64_t lo=start>a.t?start:a.t, hi=end<b.t?end:b.t;
            if(hi<=lo)continue;
            const uint64_t gap=b.t-a.t;
            if(lo!=reached||b.broken||gap>maxGap)return {S::gap,reached,quality};
            const Q q=!a.thermal.observed?Q::missing:
                (hi-a.thermal.observed<=maxAge?Q::fresh:Q::stale);
            if(static_cast<int>(q)>static_cast<int>(quality))quality=q;
            const float alpha=float((lo-a.t)+(hi-a.t))/(2.f*float(gap));
            float w[3];
            for(unsigned j=0;j<3;++j){
                w[j]=(1.f-alpha)*a.w[j]+alpha*b.w[j]-a.thermal.b[j];
                if(!std::isfinite(w[j]))return {S::sample,reached,quality};
            }
            if(!apply(lo,hi,w))return {S::apply_failed,reached,quality};
            reached=hi;
        }
        return {reached==end?S::ok:S::gap,reached,quality};
    }
public:
    bool reset(uint64_t epoch){
        if(!epoch||epoch<=epoch_)return false;
        epoch_=epoch;head_=count_=0;return true;
    }
    // A successful temperature read takes effect at the next accepted gyro boundary.
    // After the first valid reading, hold its correction on read failure (do not clear).
    bool push(uint64_t epoch,uint64_t t,float x,float y,float z,ThermalBiasSample thermal,bool discontinuity=false){
        if(!epoch_||epoch!=epoch_||!t||(count_&&t<=at(count_-1).t)||thermal.observed>t||
           !std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return false;
        for(unsigned j=0;j<3;++j){
            if(!std::isfinite(thermal.b[j])||(!thermal.observed&&thermal.b[j]!=0.f))return false;
        }
        if(count_){
            const auto& last=at(count_-1).thermal;
            if(thermal.observed<last.observed)return false;
            if(thermal.observed==last.observed){
                for(unsigned j=0;j<3;++j)if(thermal.b[j]!=last.b[j])return false;
            }
        }
        const unsigned slot=(head_+count_)%16;
        data_[slot]={t,thermal,{x,y,z},discontinuity};
        if(count_==16)head_=(head_+1)%16;else ++count_;
        return true;
    }
    ThermalHistoryStatus latestTime(uint64_t epoch,uint64_t& stamp) const {
        if(!epoch_||epoch!=epoch_)return S::epoch;
        if(count_<2)return S::count;
        stamp=at(count_-1).t;return S::ok;
    }
    // Strict mode rejects any stale/missing interval before callbacks. Permissive
    // mode continues with held/zero correction and reports worst requested quality.
    // Zero length is a no-op with quality none, not a fresh observation.
    // Apply receives temperature-corrected rate; subtract residual bias exactly once.
    // Callback false means its interval was not committed; prefix is not rolled back.
    template<class Apply>
    ThermalHistoryResult advance(uint64_t epoch,uint64_t start,uint64_t end,uint64_t maxGap,
                                  uint64_t maxAge,bool requireFresh,Apply apply) const {
        if(!epoch_||epoch!=epoch_)return {S::epoch,start,Q::none};
        if(!start||end<start||!maxGap||maxGap>20000||!maxAge)return {S::time,start,Q::none};
        if(count_<2)return {S::count,start,Q::none};
        if(start<at(0).t)return {S::stale,start,Q::none};
        if(end>at(count_-1).t)return {S::wait,start,Q::none};
        auto noop=[](uint64_t,uint64_t,const float (&)[3]){return true;};
        const auto pre=walk(start,end,maxGap,maxAge,noop);
        if(pre.status!=S::ok)return {pre.status,start,Q::none};
        if(requireFresh&&(pre.quality==Q::stale||pre.quality==Q::missing))return {S::temperature,start,pre.quality};
        auto result=walk(start,end,maxGap,maxAge,apply);
        result.quality=pre.quality;
        return result;
    }
};
} // namespace ase
