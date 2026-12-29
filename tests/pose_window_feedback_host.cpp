#include "pose_window_feedback.hpp"
#include <cassert>
#include <cstdio>
#include <thread>
using namespace ase;

int main(){
    unsigned cases=0,healthy=0;
    for(unsigned a=0;a<81;++a)for(unsigned b=0;b<27;++b){
        PoseWindowFeedback<4,3> p;
        PoseWindowFeedback<3,3> c;
        unsigned x=a,y=b;
        for(unsigned k=0;k<4;++k,x/=3)if(x%3)assert(p.record(k,x%3==2));
        for(unsigned k=0;k<3;++k,y/=3)if(y%3)assert(c.record(k,y%3==2));
        const bool expected=a==80&&b==26;
        assert(!previousPoseWindowHealthy(p,c,0));
        assert(previousPoseWindowHealthy(p,c,1)==expected);
        healthy+=expected;
        // Skip an entire window; no stale replay or synthetic success.
        assert(!previousPoseWindowHealthy(p,c,2));
        for(unsigned k=8;k<12;++k)assert(p.record(k,true));
        assert(!previousPoseWindowHealthy(p,c,3));
        for(unsigned k=6;k<9;++k)assert(c.record(k,true));
        assert(previousPoseWindowHealthy(p,c,3));
        assert(!previousPoseWindowHealthy(p,c,1));
        assert(!p.record(11,true)&&!p.record(12,true));
        assert(!c.record(8,true)&&!c.record(9,true));
        ++cases;
    }
    // Concurrent stress: immutable expected health per window, no timing claim.
    constexpr unsigned N=10001;
    PoseWindowFeedback<4,N> p;
    PoseWindowFeedback<3,N> c;
    std::atomic<unsigned> done{0};
    std::thread a([&]{for(unsigned w=0;w<N;++w){
        for(unsigned k=0;k<4;++k)assert(p.record(w*4+k,w%2==0));
        if(w%16==0)std::this_thread::yield();
    }done.fetch_add(1);});
    std::thread b([&]{for(unsigned w=0;w<N;++w){
        for(unsigned k=0;k<3;++k)assert(c.record(w*3+k,w%3!=0));
        if(w%16==0)std::this_thread::yield();
    }done.fetch_add(1);});
    // Fixed number of queries independent of scheduling; allow false negatives.
    for(unsigned i=0;i<200000;++i){
        const unsigned w=i%N;
        if(previousPoseWindowHealthy(p,c,w+1))assert(w%2==0&&w%3!=0);
    }
    a.join();b.join();assert(done.load()==2);
    assert(previousPoseWindowHealthy(p,c,N));
    std::printf("cases=%u healthy=%u stressQueries=200000 bytes=%zu lockFree=%d\n",
        cases,healthy,sizeof(p)+sizeof(c),int(p.lockFree()&&c.lockFree()));
}
