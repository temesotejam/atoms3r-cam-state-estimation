#pragma once
#include <cstdint>
namespace ase {
// Notification bits are hints only; actual inputs are synchronized separately.
struct CloneWakeBits {
    enum : uint32_t { capture=1u, ack=2u, imu=4u, reset=8u, request=16u, all=31u };
    static bool valid(uint32_t bits){return bits!=0&&(bits&~uint32_t(all))==0;}
};
struct ClonePublishWakeResult { bool published; bool notified; };
// Do not retry a successful publication merely because notification failed.
// Caller retains the queue's existing success/rollback semantics.
template<class Publish,class Notify>
ClonePublishWakeResult clonePublishThenWake(uint32_t bits,Publish publish,Notify notify){
    if(!CloneWakeBits::valid(bits)||!publish())return {false,false};
    return {true,notify(bits)};
}
} // namespace ase
