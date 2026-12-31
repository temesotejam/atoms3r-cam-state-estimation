#include "clone_gyro_history.hpp"
#include "clone_thermal_gyro_history.hpp"
#include "binary_clone_gyro_history.hpp"
#include "binary_clone_thermal_gyro_history.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include <limits>
#include <algorithm>

struct Event { uint64_t lo,hi; float w[3]; };
struct Recorder {
    std::vector<Event>& events; unsigned fail;
    bool operator()(uint64_t lo,uint64_t hi,const float (&w)[3]) const {
        events.push_back({lo,hi,{w[0],w[1],w[2]}});
        return events.size()!=fail;
    }
};
static void equal(const std::vector<Event>& a,const std::vector<Event>& b){
    assert(a.size()==b.size());
    for(unsigned i=0;i<a.size();++i){
        assert(a[i].lo==b[i].lo && a[i].hi==b[i].hi);
        assert(std::memcmp(a[i].w,b[i].w,sizeof(a[i].w))==0);
    }
}
static unsigned queries=0, accepted=0, thermalAccepted=0, callbacks=0;
static void compare(const ase::CloneGyroHistory& a,const ase_binary::CloneGyroHistory& b,
                    const ase::CloneThermalGyroHistory& c,const ase_binary::CloneThermalGyroHistory& d,
                    uint64_t e,uint64_t lo,uint64_t hi,uint64_t gap,uint64_t age,bool strict,unsigned fail){
    const auto p=a.preflight(e,lo,hi,gap); const auto q=b.preflight(e,lo,hi,gap);
    assert(int(p.status)==int(q.status)&&p.intervals==q.intervals);
    const auto t=c.preflight(e,lo,hi,gap,age,strict); const auto u=d.preflight(e,lo,hi,gap,age,strict);
    assert(int(t.status)==int(u.status)&&t.intervals==u.intervals&&int(t.quality)==int(u.quality));
    std::vector<Event> x,y;
    const auto r=a.advance(e,lo,hi,gap,Recorder{x,fail}); const auto s=b.advance(e,lo,hi,gap,Recorder{y,fail});
    assert(int(r.status)==int(s.status)&&r.reached==s.reached); equal(x,y); callbacks+=x.size();
    x.clear(); y.clear();
    const auto v=c.advance(e,lo,hi,gap,age,strict,Recorder{x,fail});
    const auto w=d.advance(e,lo,hi,gap,age,strict,Recorder{y,fail});
    assert(int(v.status)==int(w.status)&&v.reached==w.reached&&int(v.quality)==int(w.quality)); equal(x,y); callbacks+=x.size();
    ++queries; accepted+=p.status==ase::GyroHistoryStatus::ok; thermalAccepted+=t.status==ase::ThermalHistoryStatus::ok;
}
int main(){
    static_assert(sizeof(ase::CloneGyroHistory)==sizeof(ase_binary::CloneGyroHistory),"RAM");
    static_assert(sizeof(ase::CloneThermalGyroHistory)==sizeof(ase_binary::CloneThermalGyroHistory),"RAM");
    for(uint64_t base:{uint64_t(100000),std::numeric_limits<uint64_t>::max()-100000}){
        for(unsigned mode=0;mode<4;++mode){
            ase::CloneGyroHistory a; ase_binary::CloneGyroHistory b;
            ase::CloneThermalGyroHistory c; ase_binary::CloneThermalGyroHistory d;
            assert(a.reset(1)&&b.reset(1)&&c.reset(1)&&d.reset(1));
            uint64_t t=base, obs=0; float bias=0;
            std::vector<uint64_t> times;
            for(unsigned i=0;i<34;++i){
                t+=800+(i*173)%401;
                if(i%7==3){obs=t; bias=mode==3? -std::numeric_limits<float>::max():0.25f;}
                const float x=mode==3?std::numeric_limits<float>::max():float(i)*0.2f;
                const bool broken=mode==1&&i%9==4;
                assert(a.push(1,t,x,-0.3f,0.4f,broken)&&b.push(1,t,x,-0.3f,0.4f,broken));
                assert(c.push(1,t,x,-0.3f,0.4f,{obs,{bias,0,0}},broken)&&d.push(1,t,x,-0.3f,0.4f,{obs,{bias,0,0}},broken));
                times.push_back(t); if(times.size()>16)times.erase(times.begin());
                std::vector<uint64_t> ends={0,t+1};
                for(auto stamp:times){ends.push_back(stamp-1);ends.push_back(stamp);ends.push_back(stamp+1);}
                for(auto lo:ends)for(auto hi:ends)for(uint64_t gap:{uint64_t(900),uint64_t(20000)})
                    compare(a,b,c,d,1,lo,hi,gap,mode==2?500:5000,(lo&1)!=0,unsigned(hi%5));
                compare(a,b,c,d,2,t,t,20000,5000,false,0);
            }
        }
    }
    // Rebase to a single seed, then append: old epoch and stale coverage must fail.
    ase::CloneGyroHistory a; ase_binary::CloneGyroHistory b;
    ase::CloneThermalGyroHistory c; ase_binary::CloneThermalGyroHistory d;
    assert(a.reset(1)&&b.reset(1)&&c.reset(1)&&d.reset(1));
    for(uint64_t t:{1000u,2000u}){
        assert(a.push(1,t,1,2,3)&&b.push(1,t,1,2,3));
        assert(c.push(1,t,1,2,3,{1000,{0.25f,0,0}})&&d.push(1,t,1,2,3,{1000,{0.25f,0,0}}));
    }
    float r[3]={0,0,0},s[3]={0,0,0};
    assert(c.rebaseAtLatest(1,2,2000,5000,{1000,{0.5f,0,0}},r,0.01f));
    assert(d.rebaseAtLatest(1,2,2000,5000,{1000,{0.5f,0,0}},s,0.01f));
    assert(std::memcmp(r,s,sizeof(r))==0);
    compare(a,b,c,d,2,2000,2000,20000,5000,true,0);
    assert(c.push(2,3000,1,2,3,{1000,{0.5f,0,0}})&&d.push(2,3000,1,2,3,{1000,{0.5f,0,0}}));
    for(uint64_t e:{1u,2u})for(uint64_t lo:{1000u,2000u,2001u,3000u})
        compare(a,b,c,d,e,lo,3000,20000,5000,true,0);
    std::printf("queries=%u gyro_ok=%u thermal_ok=%u callback_attempts=%u sizes=%zu/%zu PASS\n",queries,accepted,thermalAccepted,callbacks,sizeof(a),sizeof(c));
}
