#include "pose_probe_completion.hpp"
#include <cassert>
#include <thread>
#include <cstdio>
using namespace ase;
struct Report { unsigned a=0,b=0; };
int main(){
    for(unsigned i=0;i<2000;++i){
        PoseProbeCompletion gate;Report r[2];
        const unsigned first=i%2,second=1-first;
        assert(!gate.ready());gate.mark(2);assert(!gate.ready());
        std::thread a([&]{r[first].a=i+1;r[first].b=i+2;gate.mark(first);gate.mark(first);});
        // This join makes the first-publisher check deterministic; second
        // publication below is observed before join to exercise acquire.
        a.join();assert(!gate.ready());
        std::thread b([&]{r[second].a=i+3;r[second].b=i+4;gate.mark(second);});
        while(!gate.ready())std::this_thread::yield();
        assert(r[first].a==i+1&&r[first].b==i+2);
        assert(r[second].a==i+3&&r[second].b==i+4);b.join();
    }
    for(unsigned missing=0;missing<4;++missing){
        PoseProbeCompletion gate;Report r[2];std::thread t[2];
        for(unsigned j=0;j<2;++j){
            if(missing&(1u<<j)){r[j].a=1;gate.mark(j);}
            else t[j]=std::thread([&,j]{r[j].a=2;r[j].b=3;gate.mark(j);});
        }
        while(!gate.ready())std::this_thread::yield();
        for(unsigned j=0;j<2;++j){assert(r[j].a==((missing&(1u<<j))?1u:2u));if(t[j].joinable())t[j].join();}
    }
    std::printf("PASS 2000 ordered + 4 launch combinations; gate=%zu B\n",sizeof(PoseProbeCompletion));
}
