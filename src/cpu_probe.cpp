// Opt-in fixed-demand probe; not an idle-time or CPU utilization counter.
#include "diagnostic_log.hpp"
#include "cpu_probe_schedule.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_timer.h>
namespace {
constexpr unsigned chunksPerJob=16;
constexpr unsigned stackBytes=4096;
uint64_t nowUs(){return static_cast<uint64_t>(esp_timer_get_time());}
unsigned long long ull(uint64_t x){return static_cast<unsigned long long>(x);}
void maxTo(uint64_t& a,uint64_t b){if(b>a)a=b;}
void probeTask(void*){
    const int core=xPortGetCoreID();
    uint32_t checksum=1u+unsigned(core);
    uint64_t window=nowUs();
    ase::ProbeSchedule schedule(window+ase::ProbeSchedule::periodUs);
    uint64_t jobs=0,done=0,miss=0,skipped=0,chunks=0,lateMax=0,responseMax=0;
    for(;;){
        const uint64_t start=nowUs();
        uint64_t release=0,lost=0;
        if(!schedule.claim(start,release,lost)){
            const TickType_t ticks=pdMS_TO_TICKS((schedule.next-start)/1000);
            vTaskDelay(ticks?ticks:1);
            continue;
        }
        ++jobs;skipped+=lost;maxTo(lateMax,start-release);
        const uint64_t deadline=schedule.next;
        unsigned n=0;
        // The finite chunk count bounds work, not wall time: preemption
        // can still move a chunk across its deadline.
        while(n<chunksPerJob && nowUs()<deadline){
            checksum=ase::probeChunk(checksum);++n;
        }
        const uint64_t end=nowUs();
        chunks+=n;maxTo(responseMax,end-release);
        if(n==chunksPerJob && end<=deadline)++done;else ++miss;
        if(end-window>=1000000){
            ASE_LOGF("cpu_probe core=%d priority=1 interval_us=%llu period_us=10000 demand_chunks=16 jobs=%llu ontime=%llu miss=%llu skipped=%llu chunks=%llu release_late_max_us=%llu response_max_us=%llu checksum=%08x stack_hwm_bytes=%u tick_ms=%u\n",
                core,ull(end-window),ull(jobs),ull(done),ull(miss),ull(skipped),ull(chunks),
                ull(lateMax),ull(responseMax),unsigned(checksum),unsigned(uxTaskGetStackHighWaterMark(nullptr)),unsigned(portTICK_PERIOD_MS));
            window=end;jobs=done=miss=skipped=chunks=lateMax=responseMax=0;
        }
        // Always block at least one tick even following an overrun.
        vTaskDelay(1);
    }
}
}
void aseStartCpuProbes(){
    const bool a=xTaskCreatePinnedToCore(probeTask,"ase_probe0",stackBytes,nullptr,1,nullptr,0)==pdPASS;
    const bool b=xTaskCreatePinnedToCore(probeTask,"ase_probe1",stackBytes,nullptr,1,nullptr,1)==pdPASS;
    ASE_LOGF("cpu_probe_start core0=%d core1=%d stack_each_bytes=%u priority=1\n",int(a),int(b),stackBytes);
}
