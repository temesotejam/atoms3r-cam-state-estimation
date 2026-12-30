#include "clone_gyro_history.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
using namespace ase;
// Single owner; injected clock; callback stages only, never modifies live state.
enum class Decision { accept, backlog, coverage, budget, late, clock, step };
struct Outcome { Decision decision; unsigned intervals; unsigned steps; };
static Outcome attempt(const CloneGyroHistory& h, uint64_t epoch, uint64_t capture,
                       uint64_t cutoff, uint64_t maxAge, unsigned backlog,
                       uint64_t scanBound, uint64_t fixedBound, uint64_t stepBound,
                       uint64_t preCost, uint64_t stepCost, bool fail, bool reverse,
                       uint64_t& now, double& live) {
    using S=GyroHistoryStatus;
    if(backlog) return {Decision::backlog,0,0};
    if(now<capture || now-capture>maxAge || now>cutoff) return {Decision::late,0,0};
    if(scanBound>cutoff-now || scanBound>maxAge-(now-capture)) return {Decision::budget,0,0};
    uint64_t end=0;
    if(h.latestTime(epoch,end)!=S::ok || end>now) return {Decision::coverage,0,0};
    unsigned n=0;
    const auto pre=h.advance(epoch,capture,end,7000,[&](uint64_t,uint64_t,const float (&)[3]){++n;return true;});
    // Actual clock would be sampled here. Costs are synthetic, not measured WCET.
    now+=preCost;
    if(now>cutoff || now-capture>maxAge) return {Decision::late,n,0};
    if(pre.status!=S::ok) return {Decision::coverage,n,0};
    const auto remaining=std::min(cutoff-now,maxAge-(now-capture));
    if(fixedBound>remaining || (n && stepBound>(remaining-fixedBound)/n)) return {Decision::budget,n,0};
    const uint64_t began=now;
    double staged=live; unsigned steps=0;
    const auto replay=h.advance(epoch,capture,end,7000,[&](uint64_t lo,uint64_t hi,const float (&w)[3]){
        ++steps; now+=stepCost;
        if(fail && steps==2) return false;
        staged+=double(w[0])*double(hi-lo)*1e-6; return true;
    });
    if(reverse) now=began-1;
    if(now<began) return {Decision::clock,n,steps};
    if(now>cutoff || now-capture>maxAge) return {Decision::late,n,steps};
    if(replay.status!=S::ok || steps!=n) return {Decision::step,n,steps};
    live=staged; return {Decision::accept,n,steps};
}
int main(){
    unsigned counts[7]={}, total=0;
    for(unsigned gap=0;gap<2;++gap) for(unsigned old=0;old<2;++old)
    for(unsigned epoch=1;epoch<=2;++epoch) for(unsigned backlog=0;backlog<2;++backlog)
    for(unsigned age: {10000u,80000u}) for(unsigned room: {50u,500u,3000u,10000u})
    for(unsigned pc: {50u,600u}) for(unsigned sc: {80u,300u})
    for(unsigned fail=0;fail<2;++fail) for(unsigned rev=0;rev<2;++rev){
        CloneGyroHistory h; assert(h.reset(1));
        for(unsigned i=0;i<20;++i) assert(h.push(1,1000+5000*i,1,0,0,gap&&i==12));
        const uint64_t capture=old?1000:41500, start=96100, cutoff=start+room;
        uint64_t now=start; double live=2;
        auto o=attempt(h,epoch,capture,cutoff,age,backlog,100,100,100,pc,sc,fail,rev,now,live);
        const unsigned n=11;
        Decision expected;
        if(backlog) expected=Decision::backlog;
        else if(start-capture>age) expected=Decision::late;
        else if(room<100) expected=Decision::budget;
        else if(epoch!=1) expected=Decision::coverage;
        else if(pc>room || start+pc-capture>age) expected=Decision::late;
        else if(old||gap) expected=Decision::coverage;
        else if(std::min<uint64_t>(room-pc,age-(start+pc-capture))<100+100*n) expected=Decision::budget;
        else if(rev) expected=Decision::clock;
        else if(pc+sc*(fail?2:n)>room || start+pc+sc*(fail?2:n)-capture>age) expected=Decision::late;
        else if(fail) expected=Decision::step;
        else expected=Decision::accept;
        assert(o.decision==expected);
        if(expected==Decision::accept){assert(o.intervals==n&&o.steps==n);assert(std::abs(live-(2+0.0545))<1e-10);}
        else assert(live==2);
        ++counts[static_cast<unsigned>(o.decision)]; ++total;
    }
    std::printf("cases=%u history=%zu accept=%u backlog=%u coverage=%u budget=%u late=%u clock=%u step=%u\n",total,sizeof(CloneGyroHistory),counts[0],counts[1],counts[2],counts[3],counts[4],counts[5],counts[6]);
}
