#include "pose_latency_histogram.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using ase::PoseLatencyHistogram;
int main(){
    const uint64_t edges[]={0,1,2,4,8,16,32,64,128,256,512,1000,2000,5000,10000};
    PoseLatencyHistogram h;
    uint32_t expected[16]={};
    for(uint64_t u=0;u<=20000;++u){
        unsigned b=0;while(b<15&&u>edges[b])++b;
        assert(h.index(u)==b);assert(h.record(u));++expected[b];
    }
    assert(h.record(std::numeric_limits<uint64_t>::max()));++expected[15];
    for(unsigned i=0;i<16;++i)assert(h.bins[i]==expected[i]);
    assert(h.count()==20002);
    // Check saturation without billions of iterations.
    h.bins[0]=std::numeric_limits<uint32_t>::max()-1;
    assert(h.record(0));assert(!h.record(0));
    assert(h.bins[0]==std::numeric_limits<uint32_t>::max());
    assert(h.count()==uint64_t(std::numeric_limits<uint32_t>::max())+20001);
    // p99 boundary and overflow: rank ceil(0.99*N) = 990.
    PoseLatencyHistogram q;
    for(unsigned i=0;i<989;++i)assert(q.record(100));
    for(unsigned i=0;i<10;++i)assert(q.record(700));
    assert(q.record(12000));
    assert(q.count()==1000&&q.bins[8]==989&&q.bins[11]==10&&q.bins[15]==1);
    std::printf("PASS 20002 samples, saturation, 1000 quantile fixture; bytes=%zu\n",sizeof(h));
}
