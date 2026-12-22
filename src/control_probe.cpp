// Finite, opt-in synthetic 1kHz workload. No motor or fusion output.
#include "diagnostic_log.hpp"
#include "cpu_probe_schedule.hpp"
#include "control_probe_window.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_timer.h>
namespace {
constexpr unsigned stackBytes=4096, chunksPerJob=4, priority=1;
constexpr uint64_t slots=10000;
uint64_t nowUs(){return static_cast<uint64_t>(esp_timer_get_time());}
unsigned long long ull(uint64_t x){return static_cast<unsigned long long>(x);}
void maxTo(uint64_t& a,uint64_t b){if(b>a)a=b;}
void wake(void* arg){xTaskNotifyGive(static_cast<TaskHandle_t>(arg));}
void park(){for(;;)vTaskSuspend(nullptr);}
void worker(void*){
    esp_timer_handle_t timer=nullptr;
    esp_timer_create_args_t args={};
    args.callback=wake;args.arg=xTaskGetCurrentTaskHandle();
    args.dispatch_method=ESP_TIMER_TASK;args.name="ase_ctrl";
    args.skip_unhandled_events=true;
    const esp_err_t create=esp_timer_create(&args,&timer);
    if(create!=ESP_OK){ASE_LOGF("ctrl_probe_invalid create=%d\n",int(create));park();}
    // Define the measurement epoch ourselves, before starting the timer.
    // Timer notification is only a wake hint; startup latency is charged.
    const uint64_t before=nowUs();
    ase::ControlProbeWindow window(before+1000,slots);
    const esp_err_t start=esp_timer_start_periodic(timer,1000);
    const uint64_t after=nowUs();
    if(start!=ESP_OK){
        esp_timer_delete(timer);
        ASE_LOGF("ctrl_probe_invalid start=%d\n",int(start));park();
    }
    uint64_t notices=0,coalesced=0,stale=0,timeouts=0,forced=0,chunks=0,lateMax=0,responseMax=0;
    uint32_t checksum=1;
    unsigned streak=0;
    while(nowUs()<window.end()){
        const uint32_t n=ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(20));
        const uint64_t t=nowUs();
        if(!n){++timeouts;streak=0;continue;}
        notices+=n;coalesced+=n-1;
        uint64_t release=0;
        if(window.claim(t,release)){
            maxTo(lateMax,t-release);
            unsigned k=0;
            while(k<chunksPerJob && nowUs()<release+1000){
                checksum=ase::probeChunk(checksum);++k;
            }
            const uint64_t finish=nowUs();
            chunks+=k;maxTo(responseMax,finish-release);
            window.complete(release,finish,k==chunksPerJob);
        }else ++stale;
        // Bound continuous readiness even with repeated stale notifications.
        // This is an intentional experimental intervention, not a hard RT guarantee.
        if(++streak==8){++forced;streak=0;vTaskDelay(1);}
    }
    window.close();
    const esp_err_t stop=esp_timer_stop(timer);
    // Keep the stopped timer and task handle valid until reboot; a pending
    // callback must never notify a deleted task. No second run without reboot.
    ASE_LOGF("ctrl_probe_final core=%d priority=%u first_us=%llu slots=%llu ontime=%llu miss=%llu skip=%llu chunks=%llu notices=%llu coalesced=%llu stale=%llu timeouts=%llu forced_yield=%llu late_max_us=%llu response_max_us=%llu start_span_us=%llu stop=%d checksum=%08x stack_hwm_bytes=%u\n",
       int(xPortGetCoreID()),priority,ull(window.first),ull(slots),ull(window.done),ull(window.miss),ull(window.skipped),ull(chunks),ull(notices),ull(coalesced),ull(stale),ull(timeouts),ull(forced),ull(lateMax),ull(responseMax),ull(after-before),int(stop),unsigned(checksum),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
    park();
}
}
void aseStartControlProbe(){
    const bool ok=xTaskCreatePinnedToCore(worker,"ase_ctrl",stackBytes,nullptr,priority,nullptr,1)==pdPASS;
    ASE_LOGF("ctrl_probe_start created=%d core=1 priority=%u stack_bytes=%u slots=10000 period_us=1000 demand_chunks=4\n",int(ok),priority,stackBytes);
}
