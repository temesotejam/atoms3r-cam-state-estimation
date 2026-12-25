#include "clone_event_wake.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main(){
    unsigned checks=0;
    for(uint32_t bits=0;bits<256;++bits){
        for(unsigned mask=0;mask<4;++mask){
            unsigned p=0,n=0;
            uint32_t seen=0;
            const bool pub=mask&1u,notify=mask&2u;
            const auto r=ase::clonePublishThenWake(bits,[&](){++p;return pub;},[&](uint32_t b){assert(p==1&&pub);++n;seen=b;return notify;});
            const bool valid=bits>0&&bits<=31;
            assert(p==unsigned(valid));assert(n==unsigned(valid&&pub));
            assert(r.published==(valid&&pub));assert(r.notified==(valid&&pub&&notify));
            assert(seen==(valid&&pub?bits:0u));++checks;
        }
    }
    for(uint32_t bits:{0x80000000u,0xffffffffu}){
        auto r=ase::clonePublishThenWake(bits,[](){assert(false);return true;},[](uint32_t){assert(false);return true;});
        assert(!r.published&&!r.notified);++checks;
    }
    std::printf("clone_event_wake_host PASS %u cases\n",checks);
}
