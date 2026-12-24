#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <type_traits>
#include <cstdint>
namespace ase {
// Task-context only. Object must outlive both tasks; initialize before launch.
// No allocation, no overwrite, no reset, no blocking tick wait.
template<class T> class CloneOwnerStaticQueue {
    static_assert(std::is_trivially_copyable<T>::value,"queue copies object bytes");
    StaticQueue_t control_{};
    alignas(T) uint8_t bytes_[sizeof(T)]{};
    QueueHandle_t handle_=nullptr;
public:
    CloneOwnerStaticQueue()=default;
    CloneOwnerStaticQueue(const CloneOwnerStaticQueue&)=delete;
    CloneOwnerStaticQueue& operator=(const CloneOwnerStaticQueue&)=delete;
    bool init(){
        if(!handle_)handle_=xQueueCreateStatic(1,sizeof(T),bytes_,&control_);
        return handle_!=nullptr;
    }
    bool send(const T& v){return handle_&&xQueueSend(handle_,&v,0)==pdPASS;}
    bool peek(T& v){return handle_&&xQueuePeek(handle_,&v,0)==pdPASS;}
    bool receive(T& v){return handle_&&xQueueReceive(handle_,&v,0)==pdPASS;}
};
} // namespace ase
