#pragma once
#include <stdint.h>
namespace ase {
// One owner, a logical absolute release grid, independent of timer phase.
struct ControlProbeWindow {
    static constexpr uint64_t periodUs=1000;
    uint64_t first, slots, next=0, done=0, miss=0, skipped=0;
    ControlProbeWindow(uint64_t start,uint64_t count):first(start),slots(count){}
    uint64_t end() const {return first+slots*periodUs;}
    bool claim(uint64_t now,uint64_t& release){
        if(now<first || now>=end())return false;
        const uint64_t slot=(now-first)/periodUs;
        if(slot<next)return false;
        skipped+=slot-next; next=slot+1;
        release=first+slot*periodUs; return true;
    }
    void complete(uint64_t release,uint64_t finish,bool full){
        if(full && finish<=release+periodUs)++done;else ++miss;
    }
    // Call only after completing any claimed job and reaching end().
    void close(){skipped+=slots-next;next=slots;}
};
}
