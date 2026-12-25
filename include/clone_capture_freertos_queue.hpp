#pragma once
#include "clone_capture_pending.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <type_traits>
namespace ase {
// Single producer, single owner, task context. Init before task launch.
// No reset/teardown during use. Unlike request/ACK queues, overwrite is intended.
class CloneCaptureStaticQueue {
    static_assert(std::is_trivially_copyable<CloneCaptureNotice>::value,"value copy");
    StaticQueue_t control_{};
    alignas(CloneCaptureNotice) uint8_t bytes_[sizeof(CloneCaptureNotice)]{};
    QueueHandle_t handle_=nullptr;
public:
    CloneCaptureStaticQueue()=default;
    CloneCaptureStaticQueue(const CloneCaptureStaticQueue&)=delete;
    CloneCaptureStaticQueue& operator=(const CloneCaptureStaticQueue&)=delete;
    bool init(){if(!handle_)handle_=xQueueCreateStatic(1,sizeof(CloneCaptureNotice),bytes_,&control_);return handle_!=nullptr;}
    bool overwrite(const CloneCaptureNotice& n){return handle_&&xQueueOverwrite(handle_,&n)==pdPASS;}
    bool receive(CloneCaptureNotice& n){return handle_&&xQueueReceive(handle_,&n,0)==pdPASS;}
};
} // namespace ase
