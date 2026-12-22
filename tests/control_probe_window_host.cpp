#include "control_probe_window.hpp"
#include <cassert>
#include <cstdio>
int main(){
    uint64_t r=0;
    ase::ControlProbeWindow w(100,5);
    assert(!w.claim(99,r));
    assert(w.claim(100,r)&&r==100);
    w.complete(r,1100,true);
    assert(!w.claim(1099,r));
    assert(w.claim(2150,r)&&r==2100&&w.skipped==1);
    w.complete(r,3101,true);
    assert(w.claim(4100,r)&&r==4100&&w.skipped==2);
    w.complete(r,4200,false);
    assert(!w.claim(5100,r));
    w.close();w.close();
    assert(w.done==1&&w.miss==2&&w.skipped==2);
    ase::ControlProbeWindow empty(100,1000);empty.close();
    assert(empty.skipped==1000&&empty.done==0);
    unsigned cases=0;
    for(uint64_t phase=0;phase<1000;++phase){
        ase::ControlProbeWindow p(100,1000);
        for(uint64_t i=0;i<1000;++i){
            assert(p.claim(100+i*1000+phase,r));
            p.complete(r,r+phase+100,true);
        }
        p.close();assert(p.done+p.miss+p.skipped==1000);
        assert(p.done==(phase<=900?1000u:0u));++cases;
    }
    std::printf("%u phase cases PASS; host sizeof=%zu\n",cases,sizeof(w));
}
