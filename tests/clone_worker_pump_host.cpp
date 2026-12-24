#include "clone_worker_pump.hpp"
#include <cassert>
#include <cstdio>
#include <cstdint>
struct Request { uint64_t seq; };
struct Reply { uint64_t seq; unsigned bank; };
struct Box {
    unsigned receives=0,sends=0,fail=0;
    bool ready=false,active=false,delivered=false;
    Request request{}; Reply out{};
    bool receive(Request& r){
        ++receives;
        if(!ready||active)return false;
        r=request;ready=false;active=true;return true;
    }
    bool reply(const Reply& r){
        ++sends;assert(active&&r.seq==request.seq);
        if(fail){--fail;return false;}
        out=r;active=false;delivered=true;return true;
    }
};
using Pump=ase::CloneWorkerPump<Request,Reply>;
int main(){
    unsigned cases=0,processed=0,retries=0;
    for(unsigned failures=0;failures<=100;++failures)
    for(unsigned rounds=1;rounds<=8;++rounds){
        Pump pump;Box b;unsigned calls=0;
        auto process=[&](const Request& r){++calls;return Reply{r.seq,calls};};
        assert(pump.step(b,process)==Pump::Step::idle);
        for(unsigned i=1;i<=rounds;++i){
            b.request={i};b.ready=true;b.delivered=false;b.fail=failures;
            const auto s=pump.step(b,process);
            assert(s==(failures?Pump::Step::deferred:Pump::Step::completed));
            const unsigned nr=b.receives;
            assert(calls==i&&pump.pending()==(failures!=0));
            for(unsigned j=0;j<failures;++j){
                auto t=pump.step(b,process);
                assert(t==(j+1==failures?Pump::Step::retried:Pump::Step::still_pending));
                assert(calls==i&&b.receives==nr);
                ++retries;
            }
            assert(!pump.pending()&&b.delivered&&b.out.seq==i&&b.out.bank==i);
            assert(pump.step(b,process)==Pump::Step::idle);
        }
        assert(b.sends==rounds*(failures+1));
        processed+=calls;++cases;
    }
    std::printf("cases=%u processed=%u retries=%u sizeof=%zu\n",cases,processed,retries,sizeof(Pump));
}
