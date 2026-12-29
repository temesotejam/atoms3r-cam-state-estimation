#include "pose_probe_telemetry.hpp"
#include <cassert>
#include <cstdio>
using namespace ase;
int main(){
    uint32_t cases=0, hidden=0, unknownWindows=0;
    // Five states per slot: missing, late success, late reject, timely reject,
    // timely success. Two 4-slot windows; exhaustive independent oracle.
    for(uint32_t code=0;code<390625;++code){
        PoseProbeTelemetry<4,2> t;
        uint32_t v=code, seen=0,oldLate=0,oldDone=0,rejects=0,lr=0,reported=0,healthy=0;
        for(uint32_t w=0;w<2;++w){
            uint32_t missing=0,late=0,reject=0,unknown=0,last=0;
            for(uint32_t k=0;k<4;++k){
                const uint32_t s=v%5;v/=5;last=s;
                if(s==0){++missing;continue;}
                ++seen;
                const bool ok=s==1||s==4, onTime=s>=3;
                if(s==1)++oldLate;
                if(s==4)++oldDone;
                if(!ok)++rejects;
                if(s==2)++lr;
                if(!onTime)++late;else if(ok)++unknown;else ++reject;
                t.observe(w*4+k,onTime,ok);
            }
            const auto r=t.ledger.read(w);
            if(last){
                ++reported;if(!missing&&!late)++healthy;
                assert(r.timing&&r.quality&&r.missing==missing&&r.late==late);
                assert(r.reject==reject&&r.unknown==unknown&&!r.fresh&&!r.stale);
            }else assert(!r.timing&&!r.quality);
        }
        assert(t.matches(seen,oldLate,oldDone,rejects));
        assert(t.lateReject==lr&&t.reported==reported&&t.healthy==healthy&&t.unreported()==2-reported);
        hidden+=lr;unknownWindows+=2-reported;++cases;
    }
    PoseProbeTelemetry<4,2> t;
    t.observe(0,true,true);t.observe(0,true,true);t.observe(8,true,true);
    assert(t.seen==1&&t.errors==2&&!t.matches(1,0,1,0));
    std::printf("cases=%u lateReject=%u unreported=%u sizeof=%zu\n",cases,hidden,unknownWindows,sizeof(t));
}
