#include "clone_publisher_guard.hpp"
#include "clone_event_wake.hpp"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <mutex>
#include <thread>
struct Endpoint { int published=0, notified=0, epilogue=0; };
using Gate=ase::ClonePublisherGuard<Endpoint,std::mutex>;
int main(){
    Gate gate; Endpoint a,b;
    assert(gate.publisherQuiescent()&&!gate.detach());
    assert(!gate.withPublisher([](Endpoint&){assert(false);}));
    unsigned conditions=0;
    for(int i=0;i<1000;++i)for(int p=0;p<2;++p)for(int n=0;n<2;++n){
        Endpoint& e=(i%2)?a:b;
        e=Endpoint{};
        assert(gate.attach(e)&&!gate.attach(a));
        assert(!gate.publisherQuiescent()&&!gate.detach());
        assert(gate.withPublisher([&](Endpoint& x){
            assert(&x==&e);
            assert(!gate.withPublisher([](Endpoint&){assert(false);}));
            auto r=ase::clonePublishThenWake(ase::CloneWakeBits::capture,[&]{
                gate.close();assert(!gate.publisherQuiescent()&&!gate.detach());
                ++x.published;return p!=0;
            },[&](uint32_t){
                assert(!gate.publisherQuiescent()&&!gate.detach());
                ++x.notified;return n!=0;
            });
            assert(r.published==(p!=0)&&r.notified==(p&&n));
            ++x.epilogue;
        }));
        assert(gate.publisherQuiescent()&&gate.detach()==&e);
        assert(e.published==1&&e.notified==p&&e.epilogue==1);
        assert(!gate.withPublisher([](Endpoint&){assert(false);}));
        ++conditions;
    }
    for(int i=0;i<1000;++i){
        Endpoint e; std::atomic<int> stage{0};
        assert(gate.attach(e));
        std::thread producer([&]{
            assert(gate.withPublisher([&](Endpoint& x){
                stage.store(1,std::memory_order_release);
                while(stage.load(std::memory_order_acquire)!=2)std::this_thread::yield();
                ++x.epilogue;
            }));
        });
        while(stage.load(std::memory_order_acquire)!=1)std::this_thread::yield();
        gate.close();assert(!gate.publisherQuiescent()&&!gate.detach());
        stage.store(2,std::memory_order_release);
        while(!gate.publisherQuiescent())std::this_thread::yield();
        assert(gate.detach()==&e&&e.epilogue==1); // before join: guard handoff
        producer.join();
    }
    assert(gate.attach(a));
    try {gate.withPublisher([](Endpoint&){throw 1;});assert(false);}catch(int){}
    gate.close();assert(gate.publisherQuiescent()&&gate.detach()==&a);
    std::printf("PASS %u conditions, 1000 thread handoffs, exception path; gate sizeof=%zu lock=%zu endpoint_ptr=%zu\n",conditions,sizeof(Gate),sizeof(std::mutex),sizeof(Endpoint*));
}
