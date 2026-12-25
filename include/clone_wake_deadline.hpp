#pragma once
#include <cstdint>
namespace ase {
// Absolute monotonic microseconds. UINT64_MAX is reserved for no deadline.
constexpr uint64_t cloneNoWakeDeadline=UINT64_MAX;
// Existing owner transport accepts age==maxAge; expire at the first later us.
// Saturation means there is no representable expiry before the sentinel.
inline uint64_t cloneFirstExpiredUs(uint64_t stamp,uint64_t maxAge){
    if(maxAge>=UINT64_MAX-stamp)return cloneNoWakeDeadline;
    return stamp+maxAge+1;
}
struct CloneWakeDeadlines {
    uint64_t imu=cloneNoWakeDeadline;
    uint64_t horizon=cloneNoWakeDeadline;
    uint64_t expire=cloneNoWakeDeadline;
    uint64_t retry=cloneNoWakeDeadline;
    uint64_t earliest()const{
        uint64_t d=imu;
        if(horizon<d)d=horizon;
        if(expire<d)d=expire;
        if(retry<d)d=retry;
        return d;
    }
};
struct CloneWakeWaitPlan { bool valid; uint32_t ticks; };
// ceil remaining time to ticks, bounded by a finite cap. Due work is serviced
// immediately. Future sub-tick work must not lead to a zero-tick busy loop.
// A tick is not a wall-clock deadline guarantee; re-read the monotonic clock
// after every wake and before accepting results. Caller must retire/advance
// serviced deadlines and check all inputs, even if notifications keep arriving.
inline CloneWakeWaitPlan cloneWakeWaitPlan(uint64_t now,uint64_t due,
    uint32_t tickHz,uint32_t capTicks){
    if(!tickHz||tickHz>1000000u||!capTicks||capTicks==UINT32_MAX)return {false,0};
    if(due==cloneNoWakeDeadline)return {true,capTicks};
    if(due<=now)return {true,0};
    const uint64_t remaining=due-now;
    const uint64_t limit=uint64_t(capTicks)*1000000u;
    // Clamp before multiplying, including arbitrarily distant deadlines.
    if(remaining>limit/tickHz)return {true,capTicks};
    return {true,uint32_t((remaining*tickHz+999999u)/1000000u)};
}
} // namespace ase
