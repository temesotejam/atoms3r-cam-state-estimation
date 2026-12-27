#include "clone_thermal_gyro_history.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
using H=ThermalHistoryStatus;
int main(){
    const uint64_t t=uint64_t(1)<<55;
    unsigned cases=0,rejects=0; double worst=0;
    for(unsigned hz:{200u,400u,1000u})for(unsigned n=2;n<=40;++n)
    for(unsigned k=0;k<32;++k){
        const uint64_t dt=1000000/hz,end=t+(n-1)*dt;
        CloneThermalGyroHistory h;assert(h.reset(7));
        ThermalBiasSample old={t,{.001f*float(k),-.012f,.023f}};
        ThermalBiasSample replacement={t,{-.002f*float(k),.032f,-.021f}};
        float r[3]={.035f,-.06f,.01f},before[3];
        const float raw[3]={.4f,-.8f,1.2f};
        for(unsigned i=0;i<n;++i)assert(h.push(7,t+i*dt,raw[0],raw[1],raw[2],old));
        for(unsigned j=0;j<3;++j)before[j]=(raw[j]-old.b[j])-r[j];
        auto unchanged=[&](){uint64_t stamp=0;assert(h.latestTime(7,stamp)==H::ok&&stamp==end);
            assert(r[0]==.035f&&r[1]==-.06f&&r[2]==.01f);};
        assert(!h.rebaseAtLatest(6,8,end,1000000,replacement,r,1e-6f));unchanged();++rejects;
        assert(!h.rebaseAtLatest(7,7,end,1000000,replacement,r,1e-6f));unchanged();++rejects;
        assert(!h.rebaseAtLatest(7,8,end-1,1000000,replacement,r,1e-6f));unchanged();++rejects;
        assert(!h.rebaseAtLatest(7,8,end,end-t-1,replacement,r,1e-6f));unchanged();++rejects;
        auto bad=replacement;bad.observed=t+1;
        assert(!h.rebaseAtLatest(7,8,end,1000000,bad,r,1e-6f));unchanged();++rejects;
        bad=replacement;bad.b[2]=std::numeric_limits<float>::infinity();
        assert(!h.rebaseAtLatest(7,8,end,1000000,bad,r,1e-6f));unchanged();++rejects;
        assert(h.rebaseAtLatest(7,8,end,end-t,replacement,r,1e-6f));
        uint64_t stamp=123;assert(h.latestTime(7,stamp)==H::epoch&&stamp==123);
        assert(h.latestTime(8,stamp)==H::count&&stamp==123);
        assert(!h.push(7,end+dt,raw[0],raw[1],raw[2],old));
        assert(!h.push(8,end+dt,raw[0],raw[1],raw[2],old));
        assert(h.push(8,end+dt,raw[0],raw[1],raw[2],replacement));
        unsigned calls=0;auto check=[&](uint64_t a,uint64_t b,const float (&w)[3]){
            assert(a==end&&b==end+dt);++calls;
            for(unsigned j=0;j<3;++j){double err=std::fabs(double(w[j]-r[j])-before[j]);if(err>worst)worst=err;assert(err<=1e-6);}
            return true;};
        assert(h.advance(8,end,end+dt,dt,1000000,true,check).status==H::ok&&calls==1);
        assert(h.advance(8,end-dt,end+dt,dt,1000000,true,check).status==H::stale&&calls==1);
        ++cases;
    }
    CloneThermalGyroHistory h;assert(h.reset(1));float r[3]={0,0,0};
    assert(h.push(1,t,0,0,0,{0,{0,0,0}}));
    assert(h.push(1,t+5000,0,0,0,{0,{0,0,0}}));
    assert(!h.rebaseAtLatest(1,2,t+5000,10000,{0,{0,0,0}},r,1e-6f));++rejects;
    assert(h.push(1,t+10000,0,0,0,{t+10000,{0,0,0}},true));
    assert(!h.rebaseAtLatest(1,2,t+10000,10000,{t+10000,{0,0,0}},r,1e-6f));++rejects;
    assert(h.push(1,t+15000,.4f,0,0,{t+10000,{0,0,0}}));
    assert(!h.rebaseAtLatest(1,2,t+15000,10000,{t+10000,{1e20f,0,0}},r,1e-6f));++rejects;
    std::printf("%u rebase cases, %u rejection checks, max rate jump %.9g rad/s, history %zu B\n",cases,rejects,worst,sizeof(h));
}
