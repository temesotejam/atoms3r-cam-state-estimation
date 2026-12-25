#pragma once
#include "clone_capture_pending.hpp"
namespace ase {
// One producer and one configuration owner; task context only. Lock protects
// metadata, never driver calls, image copies, RTOS queues or waits. All camera
// users changing configuration must obey the same gate. No concurrent teardown.
// Owner must serialize its fusion reset/dispatch with requestChange/activate.
// A queued old notice is still possible after finishCapture: validate its tag.
template<class Lock> class CloneCaptureTagGate {
    Lock lock_{};
    CloneCaptureTag tag_{};
    bool changing_=true, flight_=false;
    struct Guard {
        Lock& lock;
        explicit Guard(Lock& l):lock(l){lock.lock();}
        ~Guard(){lock.unlock();}
        Guard(const Guard&)=delete;
    };
public:
    CloneCaptureTagGate()=default;
    CloneCaptureTagGate(const CloneCaptureTagGate&)=delete;
    CloneCaptureTagGate& operator=(const CloneCaptureTagGate&)=delete;
    CloneCaptureTag snapshot(){Guard g(lock_);return changing_?CloneCaptureTag{}:tag_;}
    // Close admission immediately, even when a capture is in flight.
    bool requestChange(){Guard g(lock_);if(changing_)return false;changing_=true;return true;}
    bool readyToConfigure(){Guard g(lock_);return changing_&&!flight_;}
    // Only after configuration, required driver flush and owner reset complete.
    // Strictly increasing activation time and epoch/cal pair prohibit ABA.
    // Failure leaves admission closed; no rollback to a potentially stale tag.
    bool activate(CloneCaptureTag t){
        Guard g(lock_);
        if(!changing_||flight_||!t.epoch||t.sinceUs<=tag_.sinceUs||
           t.epoch<tag_.epoch||(t.epoch==tag_.epoch&&t.cal<=tag_.cal))return false;
        tag_=t;changing_=false;return true;
    }
    bool beginCapture(CloneCaptureTag& out){
        Guard g(lock_);if(changing_||flight_)return false;
        flight_=true;out=tag_;return true;
    }
    // Exactly one finish or abort per successful begin. Caller must release
    // the driver frame and finish publication before either operation.
    bool finishCapture(uint64_t seq,uint64_t driver,uint64_t received,CloneCaptureNotice& out){
        Guard g(lock_);if(!flight_)return false;
        flight_=false;
        return !changing_&&makeCloneCaptureNotice(tag_,tag_,seq,driver,received,out);
    }
    bool abortCapture(){Guard g(lock_);if(!flight_)return false;flight_=false;return true;}
};
} // namespace ase
