#pragma once
namespace ase {
// Stable camera-service storage; one producer, one serialized owner, task context.
// Lock must provide cross-core mutual exclusion and memory synchronization.
// Endpoint references must not escape the synchronous callback. No forced task
// deletion. This guard does not establish worker/owner/other sender quiescence.
template<class Endpoint, class Lock> class ClonePublisherGuard {
    Lock lock_{};
    Endpoint* endpoint_=nullptr;
    bool open_=false, active_=false;
    struct ScopedLock {
        Lock& lock;
        explicit ScopedLock(Lock& l):lock(l){lock.lock();}
        ~ScopedLock(){lock.unlock();}
        ScopedLock(const ScopedLock&)=delete;
    };
    struct Release {
        ClonePublisherGuard& gate;
        ~Release(){ScopedLock l(gate.lock_);gate.active_=false;}
        Release(const Release&)=delete;
        explicit Release(ClonePublisherGuard& g):gate(g){}
    };
public:
    ClonePublisherGuard()=default;
    ClonePublisherGuard(const ClonePublisherGuard&)=delete;
    ClonePublisherGuard& operator=(const ClonePublisherGuard&)=delete;
    // Owner: initialize endpoint and all other resources before registration.
    bool attach(Endpoint& e){
        ScopedLock l(lock_);
        if(endpoint_||open_||active_)return false;
        endpoint_=&e;open_=true;return true;
    }
    // Owner: prevent new producer admission, without stopping shared camera.
    void close(){ScopedLock l(lock_);open_=false;}
    bool publisherQuiescent(){ScopedLock l(lock_);return !open_&&!active_;}
    // Owner only, AFTER external drain and all other lifetime checks.
    // Returns detached endpoint; does not destroy it. Stable guard lives on.
    Endpoint* detach(){
        ScopedLock l(lock_);
        if(open_||active_)return nullptr;
        Endpoint* e=endpoint_;endpoint_=nullptr;return e;
    }
    // Callback includes tag/lease handling, publish, notify and final access.
    // No callback, queue, driver or wait under the metadata lock.
    template<class Fn> bool withPublisher(Fn fn){
        Endpoint* e;
        {ScopedLock l(lock_);if(!open_||active_||!endpoint_)return false;
         active_=true;e=endpoint_;}
        Release release(*this);
        fn(*e);return true; // admission, NOT publication or notification success
    }
};
} // namespace ase
