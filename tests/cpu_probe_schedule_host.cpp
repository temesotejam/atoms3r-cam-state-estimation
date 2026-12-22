#include "cpu_probe_schedule.hpp"
#include <cassert>
#include <cstdio>
int main(){
    ase::ProbeSchedule s(10000);uint64_t r=0,k=0;
    assert(!s.claim(9999,r,k));
    assert(s.claim(10000,r,k)&&r==10000&&k==0&&s.next==20000);
    assert(!s.claim(19999,r,k));
    assert(s.claim(44999,r,k)&&r==40000&&k==2&&s.next==50000);
    assert(!s.claim(44999,r,k));
    assert(s.claim(50000,r,k)&&r==50000&&k==0);
    // A long stall is accounted in constant time; no burst of old jobs.
    assert(s.claim(1000000050000ULL,r,k)&&r==1000000050000ULL&&k==99999999ULL);
    assert(!s.claim(r,r,k));
    uint32_t x=1;
    for(unsigned i=0;i<16;++i)x=ase::probeChunk(x);
    assert(x==0x9d2ab30aU);
    std::puts("probe schedule PASS");
}
