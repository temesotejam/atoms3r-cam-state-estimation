// Only built in the comparison environment. Producers never wait for TX.
#include "diagnostic_log.hpp"
#include "diagnostic_log_record.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <esp_timer.h>
#include <atomic>
namespace {
constexpr unsigned depth=8;
StaticQueue_t control;
alignas(4) uint8_t storage[depth*sizeof(ase::LogRecord)];
QueueHandle_t queue=nullptr;
std::atomic<uint32_t> dropped{0},badFormat{0};
void logTask(void*){
    ase::LogRecord record{};
    uint32_t shortWrites=0;
    uint64_t last=esp_timer_get_time();
    for(;;){
        if(xQueueReceive(queue,&record,pdMS_TO_TICKS(100))==pdTRUE){
            if(Serial.write(reinterpret_cast<const uint8_t*>(record.bytes),record.len)!=record.len)
                ++shortWrites;
        }
        const uint64_t now=esp_timer_get_time();
        if(now-last>=1000000){
            // A leading newline also resynchronizes after a partial USB write.
            Serial.printf("\nlogger interval_us=%llu queue_drop_total=%u format_drop_total=%u short_write_total=%u stack_hwm_bytes=%u\n",
                (unsigned long long)(now-last),unsigned(dropped.load(std::memory_order_relaxed)),
                unsigned(badFormat.load(std::memory_order_relaxed)),unsigned(shortWrites),
                unsigned(uxTaskGetStackHighWaterMark(nullptr)));
            last=now;
        }
    }
}
}
bool aseStartLogTask(){
    queue=xQueueCreateStatic(depth,sizeof(ase::LogRecord),storage,&control);
    if(!queue)return false;
    if(xTaskCreatePinnedToCore(logTask,"ase_log",4096,nullptr,1,nullptr,0)!=pdPASS){
        queue=nullptr;return false;
    }
    return true;
}
void aseLogf(const char* fmt,...){
    // Zero initialization also avoids copying uninitialized stack tail to queue.
    ase::LogRecord record{};
    va_list args;va_start(args,fmt);
    const bool ok=ase::logRecordV(record,fmt,args);va_end(args);
    if(!ok){badFormat.fetch_add(1,std::memory_order_relaxed);return;}
    if(!queue||xQueueSend(queue,&record,0)!=pdPASS)
        dropped.fetch_add(1,std::memory_order_relaxed);
}
