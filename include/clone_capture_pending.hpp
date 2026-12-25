#pragma once
#include <cstdint>
namespace ase {
struct CloneCaptureNotice { uint64_t epoch,cal,seq,driverUs,receivedUs; };
struct CloneCaptureTag { uint64_t epoch,cal,sinceUs; };
// Caller snapshots the whole tag under one lock before acquisition and after
// publication. sinceUs is the activation boundary on the driver clock; tags
// must never ABA. Calibration activation must exclude in-flight configuration.
inline bool makeCloneCaptureNotice(CloneCaptureTag before,CloneCaptureTag after,
    uint64_t seq,uint64_t driver,uint64_t received,CloneCaptureNotice& out){
    if(!before.epoch||!before.sinceUs||before.epoch!=after.epoch||
       before.cal!=after.cal||before.sinceUs!=after.sinceUs||!seq||
       driver<before.sinceUs||received<driver)return false;
    out={before.epoch,before.cal,seq,driver,received};return true;
}
// Freeze wall and latest contiguous gyro coverage BEFORE checking the queue.
inline uint64_t cloneCaptureHorizon(uint64_t wall,uint64_t lag,uint64_t gyro){
    const uint64_t h=wall>=lag?wall-lag:0;
    return h<gyro?h:gyro;
}
enum class CapturePending { empty, future, ready, invalid, expired, past, busy, clock_fault };
// Single owner. Queue::receive is a nonblocking value copy. A pending notice
// is never replaced; drop/consume explicitly after dispatch (or terminal error).
// On ready, dispatch before any IMU advance beyond its timestamp. A retryable
// history wait retains the notice, and its timestamp caps ordinary advancement.
class CloneCapturePending {
    CloneCaptureNotice f_{};
public:
    bool has()const{return f_.seq!=0;}
    const CloneCaptureNotice& notice()const{return f_;}
    void clear(){f_={};}
    uint64_t advanceLimit(uint64_t horizon)const{
        return has()&&f_.driverUs<horizon?f_.driverUs:horizon;
    }
    template<class Queue> CapturePending inspect(Queue& q,uint64_t epoch,uint64_t cal,
        uint64_t wall,uint64_t horizon,uint64_t fused,uint64_t maxAge,bool busy){
        using R=CapturePending;
        if(!wall||horizon>wall||fused>wall||!maxAge)return R::clock_fault;
        if(!has()&&!q.receive(f_))return R::empty;
        R result=R::ready;
        if(!epoch||f_.epoch!=epoch||f_.cal!=cal||!f_.seq||!f_.driverUs||
           f_.receivedUs<f_.driverUs)result=R::invalid;
        // Producer may publish after the frozen wall; recheck next tick.
        else if(f_.driverUs<=wall&&wall-f_.driverUs>maxAge)result=R::expired;
        else if(f_.driverUs<fused)result=R::past;
        else if(f_.receivedUs>wall)return R::future;
        else if(f_.driverUs>horizon)return R::future;
        else if(busy)result=R::busy;
        if(result!=R::ready)clear();
        return result;
    }
};
} // namespace ase
