#pragma once
#include "shared_camera_pool.hpp"
#include <cstring>
namespace ase {
// Task-context only. Lock must provide lock()/unlock() and inter-core
// acquire/release ordering. Metadata + lock in internal RAM; storage may be PSRAM.
// Bind once before starting tasks. Storage must outlive all calls. One producer,
// one active read per client. Callbacks must not retain data pointers or delete
// their own task. No concurrent destruction, rebind or ISR use.
template<std::size_t S,std::size_t C,class Lock> class LockedCameraPool {
    using Pool=CameraPool<S,C>;
    using Ticket=typename Pool::Ticket;
    struct Guard {
        Lock& lock;
        explicit Guard(Lock& l):lock(l){lock.lock();}
        ~Guard(){lock.unlock();}
        Guard(const Guard&)=delete;
    };
    struct Lease {
        LockedCameraPool& owner;
        Ticket ticket;
        ~Lease(){Guard g(owner.lock_);owner.pool_.release(ticket);}
        Lease(const Lease&)=delete;
        Lease(LockedCameraPool& o,Ticket t):owner(o),ticket(t){}
    };
public:
    using Frame=typename Pool::Frame;
    bool bind(uint8_t* data,std::size_t frameBytes,std::size_t storageBytes){
        if(storage_ || !data || !frameBytes || frameBytes>storageBytes/S)return false;
        storage_=data;bytes_=frameBytes;return true;
    }
    bool publishCopy(const uint8_t* src,std::size_t len,uint64_t driverUs,uint64_t receivedUs,Frame* published=nullptr){
        if(!storage_ || !src || len!=bytes_)return false;
        // Source must be independent of pool storage and live until return.
        Ticket t;
        {Guard g(lock_);t=pool_.reserve();}
        if(!t)return false;
        std::memcpy(storage_+std::size_t(t.slot)*bytes_,src,bytes_);
        {Guard g(lock_);if(!pool_.publish(t,driverUs,receivedUs))return false;}
        // Producer-owned value; caller may notify the owner after return.
        if(published){published->sequence=t.id;published->driver_us=driverUs;published->received_us=receivedUs;}
        return true;
    }
    template<class Reader> bool read(std::size_t client,Reader reader){
        if(!storage_)return false;
        Frame f;
        Ticket t;
        {Guard g(lock_);t=pool_.acquire(client,f);}
        if(!t)return false;
        Lease lease(*this,t);
        reader(static_cast<const uint8_t*>(storage_+std::size_t(t.slot)*bytes_),bytes_,f);
        return true;
    }
    // Caller must also validate epoch/calibration and deadline. Exact read is
    // best effort, not a reservation across dispatch. Callback runs unlocked;
    // the RAII lease ends before this call returns, including normal early return.
    template<class Reader> bool readExact(std::size_t client,uint64_t seq,uint64_t driverUs,Reader reader){
        if(!storage_)return false;
        Frame f;
        Ticket t;
        {Guard g(lock_);t=pool_.acquireExact(client,seq,driverUs,f);}
        if(!t)return false;
        Lease lease(*this,t);
        reader(static_cast<const uint8_t*>(storage_+std::size_t(t.slot)*bytes_),bytes_,f);
        return true;
    }
    bool drained(){Guard g(lock_);return pool_.drained();}
private:
    Lock lock_{};
    Pool pool_{};
    uint8_t* storage_=nullptr;
    std::size_t bytes_=0;
};
} // namespace ase
