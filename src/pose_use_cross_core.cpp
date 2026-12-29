#include <Arduino.h>
#include "clone_pose_use_freertos.hpp"
#include "clone_thermal_pose_snapshot.hpp"
#include "pose_latency_histogram.hpp"
using namespace ase;
namespace {
using Slot=CloneThermalRetainedSlot<ThermalPoseSnapshot>;
using Tx=PoseUseTransaction<ThermalPoseSnapshot>;
uint64_t nowUs(){return uint64_t(esp_timer_get_time());}
unsigned long long ull(uint64_t x){return static_cast<unsigned long long>(x);}
void maxTo(uint64_t& x,uint64_t y){if(y>x)x=y;}
// Each pinned worker is the only caller on its core, no nesting or ISR.
// Acquisition includes preemption before entering; hold excludes unlock
// and the last statistics updates. Diagnostic overhead is not subtracted.
struct LockStats {
    uint64_t acquired=0, before=0, count=0, waitSum=0, waitMax=0, holdSum=0, holdMax=0;
    PoseLatencyHistogram waitHist,holdHist;
};
class TimedLock {
    CloneCaptureTagSpinLock raw_;
    LockStats stats_[2];
public:
    void lock(){
        auto& s=stats_[xPortGetCoreID()];
        s.before=nowUs();
        raw_.lock();
        s.acquired=nowUs();
        const auto w=s.acquired-s.before;
        ++s.count;s.waitSum+=w;maxTo(s.waitMax,w);
    }
    void unlock(){
        auto& s=stats_[xPortGetCoreID()];
        const auto h=nowUs()-s.acquired;
        s.holdSum+=h;maxTo(s.holdMax,h);
        const auto w=s.acquired-s.before;
        raw_.unlock();
        // Single pinned writer per core; bin updates outside shared lock.
        s.waitHist.record(w);s.holdHist.record(h);
    }
    const LockStats& own()const{return stats_[xPortGetCoreID()];}
};
static TimedLock mux;
static PoseUseBootClock clockUs;
static OwnerLifetimeCounter<> counter;
static OwnerLifetimeHandle owner;
static PoseUsePolicy<> policy(counter);
static Slot slot;
static Tx::Mailbox box;
using Api=PoseUseSerialized<ThermalPoseSnapshot,TimedLock,PoseUseBootClock>;
static Api api(mux,clockUs,slot,owner,policy,box);
static uint64_t firstUs;
constexpr uint64_t duration=5000000;
constexpr unsigned stackBytes=4096;
struct Worker {
    const char* name;
    uint64_t period;
    bool producer;
};
static Worker prod={"pose-prod",2500,true},cons={"pose-cons",1000,false};
void wake(void* arg){xTaskNotifyGive(static_cast<TaskHandle_t>(arg));}
void park(){for(;;)vTaskSuspend(nullptr);}
bool publish(){
    mux.lock();
    const uint64_t t=nowUs();
    bool ok=slot.advance(t,PoseThermalProvenance::fresh);
    const auto ticket=slot.ticket();
    // Synthetic stationary pose, not a sensor measurement.
    const ThermalPoseSnapshot s={ticket,{1,0,0,0},{0,0,0},t,t,20000,20000};
    ok=ok&&slot.publish(ticket,&s,t)==RetainedPublish::stored;
    mux.unlock();
    return ok;
}
void printHist(const char* workerName,const char* metric,const PoseLatencyHistogram& h){
    const auto& b=h.bins;
    Serial.printf("%s hist=%s count=%llu bins=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",
      workerName,metric,ull(h.count()),unsigned(b[0]),unsigned(b[1]),unsigned(b[2]),unsigned(b[3]),
      unsigned(b[4]),unsigned(b[5]),unsigned(b[6]),unsigned(b[7]),unsigned(b[8]),unsigned(b[9]),
      unsigned(b[10]),unsigned(b[11]),unsigned(b[12]),unsigned(b[13]),unsigned(b[14]),unsigned(b[15]));
}
void worker(void* arg){
    const Worker& w=*static_cast<Worker*>(arg);
    esp_timer_handle_t timer=nullptr;
    esp_timer_create_args_t args={};
    args.callback=wake;args.arg=xTaskGetCurrentTaskHandle();
    args.dispatch_method=ESP_TIMER_TASK;args.name=w.name;
    args.skip_unhandled_events=true;
    const auto create=esp_timer_create(&args,&timer);
    if(create!=ESP_OK){Serial.printf("%s invalid create=%d\n",w.name,int(create));park();}
    const auto start=esp_timer_start_periodic(timer,w.period);
    if(start!=ESP_OK){Serial.printf("%s invalid start=%d\n",w.name,int(start));park();}
    const uint64_t end=firstUs+duration, slots=duration/w.period;
    uint64_t next=0, skipped=0, claimed=0, done=0, late=0, rejects[4]={}, maxResponse=0;
    uint64_t notices=0, coalesced=0, timeouts=0;
    PoseLatencyHistogram startHist,responseHist;
    while(nowUs()<end){
        const uint32_t n=ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(20));
        if(!n){++timeouts;continue;}
        notices+=n;coalesced+=n-1;
        const auto t=nowUs();
        if(t<firstUs||t>=end)continue;
        const uint64_t k=(t-firstUs)/w.period;
        if(k<next)continue;
        skipped+=k-next;next=k+1;++claimed;
        const auto release=firstUs+k*w.period;
        const auto deadline=release+w.period;
        bool ok=false;
        if(w.producer){ok=publish();if(!ok)++rejects[0];}
        else{
            Tx::Capture c;Tx::Prepared p;PoseUseCommit out{};
            if(!api.capture(c))++rejects[0];
            else if(!Tx::prepare(c,nowUs(),deadline,p))++rejects[1];
            else if(!api.commit(p))++rejects[2];
            else if(!api.consume(0,out))++rejects[3]; // logical only
            else ok=true;
        }
        const auto finish=nowUs();
        maxTo(maxResponse,finish-release);
        startHist.record(t-release);responseHist.record(finish-release);
        if(ok){if(finish<=deadline)++done;else ++late;}
    }
    skipped+=slots-next;
    const auto stop=esp_timer_stop(timer);
    // No deletion: callback may still reference task; one run per boot.
    // The other core writes only its own LockStats, not this one.
    const auto& s=mux.own();
    Serial.printf("%s core=%d slots=%llu claimed=%llu skip=%llu ontime=%llu late=%llu r0=%llu r1=%llu r2=%llu r3=%llu responseMaxUs=%llu notices=%llu coalesced=%llu timeouts=%llu locks=%llu waitSumUs=%llu waitMaxUs=%llu holdSumUs=%llu holdMaxUs=%llu stackHwmBytes=%u stop=%d\n",
      w.name,int(xPortGetCoreID()),ull(slots),ull(claimed),ull(skipped),ull(done),ull(late),
      ull(rejects[0]),ull(rejects[1]),ull(rejects[2]),ull(rejects[3]),ull(maxResponse),ull(notices),ull(coalesced),ull(timeouts),
      ull(s.count),ull(s.waitSum),ull(s.waitMax),ull(s.holdSum),ull(s.holdMax),
      unsigned(uxTaskGetStackHighWaterMark(nullptr)),int(stop));
    printHist(w.name,"slot-start-us",startHist);
    printHist(w.name,"slot-response-us",responseHist);
    printHist(w.name,"lock-wait-us",s.waitHist);
    printHist(w.name,"lock-hold-us",s.holdHist);
    park();
}
}
void setup(){
    Serial.begin(115200);delay(1000);
    // Initialize before either task exists. No mutation outside shared mux
    // once tasks run; no owner replacement or real anchor recovery here.
    owner=counter.issue();
    const PoseExtrapolationBudget b={.1f,2.f,.1f,1e-6f,20000};
    if(!owner.valid()||!policy.replace(b)||!slot.initialize(1,1,nowUs(),true)){
        Serial.println("pose-cross-core invalid initialization");return;
    }
    firstUs=nowUs()+500000;
    const bool a=xTaskCreatePinnedToCore(worker,prod.name,stackBytes,&prod,1,nullptr,0)==pdPASS;
    const bool bOk=xTaskCreatePinnedToCore(worker,cons.name,stackBytes,&cons,1,nullptr,1)==pdPASS;
    Serial.printf("pose-cross-core created=%d,%d lockBytes=%u statsBytes=%u tickHz=%u firstUs=%llu\n",
      int(a),int(bOk),unsigned(sizeof(mux)),unsigned(sizeof(LockStats)),unsigned(configTICK_RATE_HZ),ull(firstUs));
}
void loop(){delay(1000);}
