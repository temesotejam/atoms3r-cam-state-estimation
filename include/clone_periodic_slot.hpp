#pragma once
#include <cstdint>
namespace ase {
// Caller has already waited for the next scheduled tick. The unsigned delta
// is valid across tick rollover, provided wake is not before scheduled and
// the finite run cannot span a full counter wrap.
struct ClonePeriodicSlot { uint32_t skipped; bool execute; };
inline ClonePeriodicSlot clonePeriodicSlot(uint32_t late,uint32_t period,uint32_t remaining){
    if(!period||!remaining)return {remaining,false};
    const uint32_t missed=late/period;
    return missed>=remaining?ClonePeriodicSlot{remaining,false}:ClonePeriodicSlot{missed,true};
}
}
