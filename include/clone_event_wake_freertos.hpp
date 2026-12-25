#pragma once
#include "clone_event_wake.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
namespace ase {
// Task context only; destination must be live and reserve notification index 0.
// No teardown or handle replacement while producers are active.
inline bool cloneWakeTask(TaskHandle_t task,uint32_t bits){
    return task&&CloneWakeBits::valid(bits)&&xTaskNotify(task,bits,eSetBits)==pdPASS;
}
// Only the receiving task calls this. Never clear pending state before waiting.
// The caller rechecks ALL inputs on every return, even timeout; bits are hints.
// Reject infinite waits: deadlines and ACK retry must retain a finite wake.
inline bool cloneWaitWake(TickType_t ticks,uint32_t& bits){
    bits=0;
    if(ticks==portMAX_DELAY)return false;
    uint32_t value=0;
    const bool ready=xTaskNotifyWait(0,UINT32_MAX,&value,ticks)==pdTRUE;
    if(ready)bits=value;
    return ready;
}
} // namespace ase
