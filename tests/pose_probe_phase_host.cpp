#include "pose_probe_phase.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
int main(){
    PoseProbePhase p;
    unsigned trials=0, overlaps=0;
    // Ideal periodic publication, publication first at equal timestamp.
    for(uint64_t a=0;a<3000;++a){
        for(uint64_t d: {0ull,50ull,100ull,500ull,1000ull}){
            // For a>=2500 simulate a missed producer period, then next at 5000.
            const uint64_t boundary=a<2500?2500:5000;
            const bool fresh=a+d>=boundary;
            PoseProbeStamp c{10000+a,10000,1};
            PoseProbeStamp m{10000+a+d,fresh?10000+boundary:10000,fresh?2ull:1ull};
            assert(p.capture(c));
            assert(p.commit(c,m,!fresh));
            ++trials;overlaps+=fresh;
        }
    }
    assert(trials==15000&&overlaps==1650);
    assert(p.age.count()==trials&&p.interval.count()==trials);
    assert(PoseProbePhase::sum(p.attempts)==trials);
    assert(PoseProbePhase::sum(p.advanced)==overlaps);
    assert(PoseProbePhase::sum(p.rejected)==overlaps);
    assert(p.advancedAccepted==0&&p.invalid==0);
    for(unsigned i=0;i<6;++i)assert(p.attempts[i]==2500);
    assert(!p.capture({1,0,0}));
    assert(!p.capture({1,2,1}));
    assert(!p.commit({10,0,2},{9,0,2},false));
    assert(!p.commit({10,0,2},{11,0,1},false));
    assert(!p.commit({10,0,2},{11,1,2},false));
    assert(!p.commit({10,2,2},{11,1,3},false));
    assert(p.invalid==6&&p.interval.count()==trials);
    // Deadline/policy failure without a publication, and an anomalous accept.
    assert(p.commit({10,0,1},{11,0,1},false));
    assert(p.commit({10,0,1},{11,10,2},true));
    assert(p.advancedAccepted==1&&PoseProbePhase::sum(p.rejected)==overlaps+1);
    std::printf("phase trials=%u overlap=%u sizeof=%zu PASS\n",trials,overlaps,sizeof(p));
}
