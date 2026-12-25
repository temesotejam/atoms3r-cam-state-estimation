#pragma once
#include "clone_capture_dispatch.hpp"
#include "clone_event_wake.hpp"
#include <utility>
namespace ase {
struct CloneCaptureWakeResult { CaptureDispatch dispatch; bool notified; };
// Notify only after the full capture transaction has committed, not inside
// Queue::send (which precedes the owner state commit). The worker may still
// receive by timeout; it must never inspect the owner's mutable state.
// A failed wake does not undo or retry a sent request.
template<class Notify,class... Args>
CloneCaptureWakeResult dispatchCloneCaptureAndWake(Notify notify,Args&&... args){
    const auto s=dispatchCloneCapture(std::forward<Args>(args)...);
    return {s,s==CaptureDispatch::sent&&notify(CloneWakeBits::request)};
}
} // namespace ase
