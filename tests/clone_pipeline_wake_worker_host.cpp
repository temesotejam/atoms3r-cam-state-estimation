#include "clone_pipeline_wake_worker.hpp"
#include <cassert>
#include <cstdio>
#include <cstdint>
struct Request { uint64_t seq; };
struct Reply { uint64_t seq; };
struct Box {
    unsigned fail=0,sends=0; bool ready=true,active=false,delivered=false;
    bool receive(Request& r){if(!ready||active)return false;ready=false;active=true;r={1};return true;}
    bool reply(const Reply& r){++sends;assert(active&&r.seq==1);if(fail){--fail;return false;}active=false;delivered=true;return true;}
};
int main(){
    using Pump=ase::CloneWorkerPump<Request,Reply>;using S=Pump::Step;
    unsigned cases=0,attempts=0;
    for(unsigned failures=0;failures<=100;++failures)for(unsigned ok=0;ok<2;++ok){
        Pump pump;Box box;box.fail=failures;unsigned processed=0,wakes=0;
        auto process=[&](Request r){++processed;return Reply{r.seq};};
        auto notify=[&](uint32_t bits){assert(bits==ase::CloneWakeBits::ack&&box.delivered&&!box.active&&!pump.pending());++wakes;return ok!=0;};
        for(unsigned i=0;i<=failures;++i){
            auto r=ase::stepCloneWorkerAndWake(pump,box,process,notify);
            const S expect=i==failures?(i?S::retried:S::completed):(i?S::still_pending:S::deferred);
            assert(r.step==expect&&r.notified==(i==failures&&ok));
            assert(processed==1&&wakes==unsigned(i==failures));++attempts;
        }
        auto idle=ase::stepCloneWorkerAndWake(pump,box,process,notify);
        assert(idle.step==S::idle&&!idle.notified&&processed==1&&wakes==1&&box.sends==failures+1);++cases;
    }
    std::printf("worker wake cases=%u attempts=%u\n",cases,attempts);
}
