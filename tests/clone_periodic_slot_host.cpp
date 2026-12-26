#include "clone_periodic_slot.hpp"
#include <cassert>
#include <cstdio>
int main(){unsigned checks=0;for(uint32_t p=1;p<=5;p+=4)for(uint32_t remaining=1;remaining<=100;remaining++)for(uint32_t late=0;late<=600;late++){
    uint32_t skip=0;while(skip<remaining&&(skip+1)*p<=late)++skip;
    auto r=ase::clonePeriodicSlot(late,p,remaining);assert(r.skipped==skip&&r.execute==(skip<remaining));++checks;
    const uint32_t planned=0xfffffff0u,now=planned+late;
    auto w=ase::clonePeriodicSlot(now-planned,p,remaining);assert(w.skipped==skip&&w.execute==r.execute);++checks;
}assert(!ase::clonePeriodicSlot(0,0,5).execute);assert(!ase::clonePeriodicSlot(0,1,0).execute);printf("PASS %u conditions\n",checks);}
