#include "clone_gyro_history.hpp"
#include "clone_thermal_gyro_history.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
using namespace ase;
using Q=ThermalQuality;
enum class D { accept, backlog, coverage, temperature, budget, late, clock, step };
struct Pre { D d; unsigned n; Q q; };
struct Out { D d; unsigned n, steps; Q q; };
struct Plain {
    CloneGyroHistory h;
    bool latest(uint64_t e,uint64_t& t) const {return h.latestTime(e,t)==GyroHistoryStatus::ok;}
    template<class F> bool replay(uint64_t e,uint64_t a,uint64_t b,F f) const {
        return h.advance(e,a,b,7000,f).status==GyroHistoryStatus::ok;
    }
    Pre count(bool modern,uint64_t e,uint64_t a,uint64_t b) const {
        if(modern){auto p=h.preflight(e,a,b,7000);return {p.status==GyroHistoryStatus::ok?D::accept:D::coverage,p.intervals,Q::none};}
        unsigned n=0; bool ok=replay(e,a,b,[&](uint64_t,uint64_t,const float (&)[3]){++n;return true;});
        return {ok?D::accept:D::coverage,n,Q::none};
    }
};
struct Thermal {
    CloneThermalGyroHistory h; bool strict; uint64_t tempAge;
    bool latest(uint64_t e,uint64_t& t) const {return h.latestTime(e,t)==ThermalHistoryStatus::ok;}
    template<class F> bool replay(uint64_t e,uint64_t a,uint64_t b,F f) const {
        return h.advance(e,a,b,7000,tempAge,strict,f).status==ThermalHistoryStatus::ok;
    }
    Pre count(bool modern,uint64_t e,uint64_t a,uint64_t b) const {
        using S=ThermalHistoryStatus;
        unsigned n=0; S s; Q q;
        if(modern){auto p=h.preflight(e,a,b,7000,tempAge,strict);s=p.status;n=p.intervals;q=p.quality;}
        else {auto p=h.advance(e,a,b,7000,tempAge,strict,[&](uint64_t,uint64_t,const float (&)[3]){++n;return true;});s=p.status;q=p.quality;}
        return {s==S::ok?D::accept:(s==S::temperature?D::temperature:D::coverage),n,q};
    }
};
// Candidate only: single owner, unchanged history during count/replay, synthetic clock.
template<class H> Out attempt(const H& h,bool modern,uint64_t epoch,uint64_t capture,
    uint64_t now,uint64_t room,uint64_t age,unsigned backlog,uint64_t pc,uint64_t sc,
    bool fail,bool reverse,double& live){
    const uint64_t cutoff=now+room;
    if(backlog)return {D::backlog,0,0,Q::none};
    if(now<capture||now-capture>age)return {D::late,0,0,Q::none};
    if(std::min(room,age-(now-capture))<100)return {D::budget,0,0,Q::none};
    uint64_t end=0;
    if(!h.latest(epoch,end)||end>now)return {D::coverage,0,0,Q::none};
    auto p=h.count(modern,epoch,capture,end);
    now+=pc;
    if(now>cutoff||now-capture>age)return {D::late,p.n,0,p.q};
    if(p.d!=D::accept)return {p.d,p.n,0,p.q};
    const auto remaining=std::min(cutoff-now,age-(now-capture));
    if(remaining<100||p.n>(remaining-100)/100)return {D::budget,p.n,0,p.q};
    const uint64_t began=now;
    double staged=live;unsigned steps=0;
    bool ok=h.replay(epoch,capture,end,[&](uint64_t lo,uint64_t hi,const float (&w)[3]){
        ++steps;now+=sc;if(fail&&steps==2)return false;
        staged+=double(w[0])*double(hi-lo)*1e-6;return true;
    });
    if(reverse)now=began-1;
    if(now<began)return {D::clock,p.n,steps,p.q};
    if(now>cutoff||now-capture>age)return {D::late,p.n,steps,p.q};
    if(!ok||steps!=p.n)return {D::step,p.n,steps,p.q};
    live=staged;return {D::accept,p.n,steps,p.q};
}
struct Stats {unsigned cases=0,accepted=0,temp=0,late=0,fastAccepted=0,gained=0,lost=0,nonzero=0,fastNonzero=0;};
template<class H> void compare(const H& h,Stats& s,uint64_t e,uint64_t cap,uint64_t age,
    uint64_t room,unsigned backlog,uint64_t pc,uint64_t sc,bool fail,bool rev,double rate,Q quality){
    double a=2,b=2,c=2;
    const auto old=attempt(h,false,e,cap,96100,room,age,backlog,pc,sc,fail,rev,a);
    const auto same=attempt(h,true,e,cap,96100,room,age,backlog,pc,sc,fail,rev,b);
    const auto fast=attempt(h,true,e,cap,96100,room,age,backlog,pc/2,sc,fail,rev,c);
    assert(old.d==same.d&&old.n==same.n&&old.steps==same.steps&&old.q==same.q&&a==b);
    auto check=[&](Out o,double value){
        if(o.d==D::accept){assert(o.q==(cap==96000?Q::none:quality));assert(std::abs(value-(2+rate*double(96000-cap)*1e-6))<1e-10);}
        else assert(value==2);
    };
    check(old,a);check(same,b);check(fast,c);
    s.nonzero+=old.d==D::accept&&cap!=96000;s.fastNonzero+=fast.d==D::accept&&cap!=96000;
    ++s.cases;s.accepted+=old.d==D::accept;s.temp+=old.d==D::temperature;s.late+=old.d==D::late;
    s.fastAccepted+=fast.d==D::accept;s.gained+=old.d!=D::accept&&fast.d==D::accept;s.lost+=old.d==D::accept&&fast.d!=D::accept;
}
static void print(const char* name,const Stats& s){
    std::printf("%s cases=%u accept=%u temperature=%u late=%u half-pre-cost-accept=%u gained=%u lost=%u nonzero=%u fast-nonzero=%u\n",name,s.cases,s.accepted,s.temp,s.late,s.fastAccepted,s.gained,s.lost,s.nonzero,s.fastNonzero);
    assert(s.lost==0);
}
int main(){
    Stats plain,thermal[6];
    for(unsigned gap=0;gap<2;++gap){
        Plain p;assert(p.h.reset(1));
        for(unsigned i=0;i<20;++i)assert(p.h.push(1,1000+5000*i,1,0,0,gap&&i==12));
        for(unsigned mode=0;mode<3;++mode)for(unsigned strict=0;strict<2;++strict){
            Thermal t{{},bool(strict),10000};assert(t.h.reset(1));
            for(unsigned i=0;i<20;++i){uint64_t stamp=1000+5000*i;
                ThermalBiasSample bias={mode==0?stamp:mode==1?1000u:0u,{mode==2?0.f:0.25f,0,0}};
                assert(t.h.push(1,stamp,1,0,0,bias,gap&&i==12));}
            for(uint64_t e:{1u,2u})for(uint64_t cap:{1000u,41500u,96000u})
            for(uint64_t age:{10000u,80000u})for(uint64_t room:{50u,500u,1300u,3000u,10000u})
            for(unsigned backlog=0;backlog<2;++backlog)for(uint64_t pc:{50u,600u})
            for(uint64_t sc:{80u,300u})for(unsigned fail=0;fail<2;++fail)for(unsigned rev=0;rev<2;++rev){
                if(mode==0&&!strict)compare(p,plain,e,cap,age,room,backlog,pc,sc,fail,rev,1,Q::none);
                compare(t,thermal[mode*2+strict],e,cap,age,room,backlog,pc,sc,fail,rev,mode==2?1:0.75,mode==0?Q::fresh:mode==1?Q::stale:Q::missing);
            }
        }
    }
    print("plain",plain);for(unsigned i=0;i<6;++i){std::printf("thermal mode=%u strict=%u ",i/2,i%2);print("",thermal[i]);}
}
