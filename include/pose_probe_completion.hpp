#pragma once
#include <atomic>
#include <cstdint>
namespace ase {
// One-shot publication: each worker stops writing its report before mark.
// A failed task launch is marked by the supervisor instead of that worker.
class PoseProbeCompletion {
    std::atomic<uint32_t> bits_{0};
public:
    void mark(unsigned worker){
        if(worker<2)bits_.fetch_or(uint32_t(1)<<worker,std::memory_order_acq_rel);
    }
    bool ready()const{return bits_.load(std::memory_order_acquire)==3u;}
};
}
