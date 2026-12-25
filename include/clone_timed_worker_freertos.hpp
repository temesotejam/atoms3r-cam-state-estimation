#pragma once
#include "clone_timed_worker.hpp"
#include "clone_event_wake_freertos.hpp"
namespace ase {
// Execute a fresh plan in worker task context. True means a valid plan,
// not that a notification was delivered. All inputs must be rechecked.
// Do not clear pending notification bits during the delay branch.
inline bool cloneExecuteTimedWait(CloneTimedWait p,uint32_t& bits){
    bits=0;
    if(!p.valid||uint64_t(p.ticks)>=uint64_t(portMAX_DELAY))return false;
    if(p.notification)cloneWaitWake(TickType_t(p.ticks),bits);
    else if(p.ticks)vTaskDelay(TickType_t(p.ticks));
    return true;
}
} // namespace ase
