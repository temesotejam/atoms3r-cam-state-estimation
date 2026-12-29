#include <Arduino.h>
#include "clone_pose_use_freertos.hpp"
#include "clone_thermal_pose_snapshot.hpp"
#include "pose_latency_histogram.hpp"
#include "pose_probe_completion.hpp"
#include "pose_probe_phase.hpp"
#ifndef ASE_POSE_WINDOW_TELEMETRY
#define ASE_POSE_WINDOW_TELEMETRY 0
#endif
#if ASE_POSE_WINDOW_TELEMETRY
#include "pose_probe_telemetry.hpp"
#endif
#ifndef ASE_POSE_CAMERA_MODE
#define ASE_POSE_CAMERA_MODE 0
#endif
#if ASE_POSE_CAMERA_MODE
#include "pose_camera_load.hpp"
#endif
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
    // Supervisor only, after acquiring both completion bits.
    const LockStats& forCore(unsigned core)const{return stats_[core];}
};
static TimedLock mux;
// Only the producer mutates these under mux; the consumer clock reads
// them under the same mux. No extra time read or new lock per transaction.
static uint64_t publishedSample=0,publishedSerial=0;
struct ProbeClock {
    PoseProbeStamp last{};
    int64_t operator()(){
        const int64_t t=esp_timer_get_time();
        last={t>=0?uint64_t(t):0,publishedSample,publishedSerial};
        return t;
    }
};
static ProbeClock clockUs;
static PoseProbePhase phase;
static OwnerLifetimeCounter<> counter;
static OwnerLifetimeHandle owner;
static PoseUsePolicy<> policy(counter);
static Slot slot;
static Tx::Mailbox box;
using Api=PoseUseSerialized<ThermalPoseSnapshot,TimedLock,ProbeClock>;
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
struct WorkerReport {
    const char* errorStage=nullptr;
    int code=0,core=-1;
    unsigned stackHwmBytes=0;
    uint64_t slots=0,skipped=0,claimed=0,done=0,late=0,rejects[4]={},maxResponse=0;
    uint64_t notices=0,coalesced=0,timeouts=0,finishUs=0,timerBefore=0,timerAfter=0;
    PoseLatencyHistogram startHist,responseHist;
};
static WorkerReport reports[2];
static PoseProbeCompletion completion;
#if ASE_POSE_WINDOW_TELEMETRY
// Both use the common firstUs and slot clock: 40/100 slots per 100ms.
static PoseProbeTelemetry<40> prodTelemetry;
static PoseProbeTelemetry<100> consTelemetry;
template<class T> void printTelemetry(const char* name,const T& t,const WorkerReport& r){
    const auto rejects=r.rejects[0]+r.rejects[1]+r.rejects[2]+r.rejects[3];
    Serial.printf("%s telemetry bytes=%u seen=%u lateAll=%u lateReject=%u timelyReject=%u timelySyntheticUnknown=%u reported=%u healthy=%u unreported=%u errors=%u matches=%d\n",
      name,unsigned(sizeof(t)),unsigned(t.seen),unsigned(t.late),unsigned(t.lateReject),
      unsigned(t.timelyReject),unsigned(t.timelyUnknown),unsigned(t.reported),
      unsigned(t.healthy),unsigned(t.unreported()),unsigned(t.errors),
      int(t.matches(r.claimed,r.late,r.done,rejects)));
}
#endif
#if ASE_POSE_CAMERA_MODE
static PoseCameraLoad cameraLoad;
#endif
static bool runStarted=false,printed=false;
unsigned indexOf(const Worker& w){return w.producer?0u:1u;}
void completeFailure(unsigned i,const char* stage,int code){
    auto& r=reports[i];r.errorStage=stage;r.code=code;r.finishUs=nowUs();
    completion.mark(i);
}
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
    if(ok){publishedSample=t;++publishedSerial;}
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
    const unsigned i=indexOf(w);
    auto& r=reports[i];r.core=xPortGetCoreID();
    esp_timer_handle_t timer=nullptr;
    esp_timer_create_args_t args={};
    args.callback=wake;args.arg=xTaskGetCurrentTaskHandle();
    args.dispatch_method=ESP_TIMER_TASK;args.name=w.name;
    args.skip_unhandled_events=true;
    const auto create=esp_timer_create(&args,&timer);
    if(create!=ESP_OK){completeFailure(i,"timer-create",int(create));park();return;}
    r.timerBefore=nowUs();
    const auto start=esp_timer_start_periodic(timer,w.period);
    r.timerAfter=nowUs();
    if(start!=ESP_OK){completeFailure(i,"timer-start",int(start));park();return;}
    const uint64_t end=firstUs+duration, slots=duration/w.period;
    r.slots=slots;
    uint64_t next=0;
    auto& skipped=r.skipped;auto& claimed=r.claimed;auto& done=r.done;
    auto& late=r.late;auto& rejects=r.rejects;auto& maxResponse=r.maxResponse;
    auto& notices=r.notices;auto& coalesced=r.coalesced;auto& timeouts=r.timeouts;
    auto& startHist=r.startHist;auto& responseHist=r.responseHist;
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
            else{
                const auto captured=clockUs.last;
                // Take the existing prepare clock before any histogram work.
                const bool prepared=Tx::prepare(c,nowUs(),deadline,p);
                if(!prepared)++rejects[1];
                else{
                    const bool committed=api.commit(p);
                    const auto commitStamp=clockUs.last;
                    if(!committed)++rejects[2];
                    else if(!api.consume(0,out))++rejects[3]; // logical only
                    else ok=true;
                    phase.commit(captured,commitStamp,committed);
                }
                phase.capture(captured); // outside lock and after authorization
            }
        }
        const auto finish=nowUs();
        maxTo(maxResponse,finish-release);
        startHist.record(t-release);responseHist.record(finish-release);
        if(ok){if(finish<=deadline)++done;else ++late;}
#if ASE_POSE_WINDOW_TELEMETRY
        // Same finish timestamp, including rejected paths. No extra clock read.
        if(w.producer)prodTelemetry.observe(uint32_t(k),finish<=deadline,ok);
        else consTelemetry.observe(uint32_t(k),finish<=deadline,ok);
#endif
    }
    skipped+=slots-next;
    const auto stop=esp_timer_stop(timer);
    // No deletion: callback may still reference task; one run per boot.
    r.code=int(stop);r.stackHwmBytes=unsigned(uxTaskGetStackHighWaterMark(nullptr));
    r.finishUs=nowUs();
    completion.mark(i); // Last report/statistics write; callbacks only notify.
    park();
}
void printReport(const Worker& w){
    const auto& r=reports[indexOf(w)];
    if(r.errorStage){
        Serial.printf("%s invalid stage=%s code=%d finishUs=%llu\n",
          w.name,r.errorStage,r.code,ull(r.finishUs));return;
    }
    const auto& s=mux.forCore(indexOf(w));
    const bool counts=r.claimed+r.skipped==r.slots &&
      r.done+r.late+r.rejects[0]+r.rejects[1]+r.rejects[2]+r.rejects[3]==r.claimed &&
      r.startHist.count()==r.claimed && r.responseHist.count()==r.claimed &&
      s.waitHist.count()==s.count && s.holdHist.count()==s.count;
    Serial.printf("%s core=%d slots=%llu claimed=%llu skip=%llu ontime=%llu late=%llu r0=%llu r1=%llu r2=%llu r3=%llu responseMaxUs=%llu notices=%llu coalesced=%llu timeouts=%llu locks=%llu waitSumUs=%llu waitMaxUs=%llu holdSumUs=%llu holdMaxUs=%llu stackHwmBytes=%u stop=%d finishUs=%llu countsOk=%d\n",
      w.name,r.core,ull(r.slots),ull(r.claimed),ull(r.skipped),ull(r.done),ull(r.late),
      ull(r.rejects[0]),ull(r.rejects[1]),ull(r.rejects[2]),ull(r.rejects[3]),ull(r.maxResponse),ull(r.notices),ull(r.coalesced),ull(r.timeouts),
      ull(s.count),ull(s.waitSum),ull(s.waitMax),ull(s.holdSum),ull(s.holdMax),
      r.stackHwmBytes,r.code,ull(r.finishUs),int(counts));
#if ASE_POSE_WINDOW_TELEMETRY
    if(w.producer)printTelemetry(w.name,prodTelemetry,r);
    else printTelemetry(w.name,consTelemetry,r);
#endif
    printHist(w.name,"slot-start-us",r.startHist);
    printHist(w.name,"slot-response-us",r.responseHist);
    printHist(w.name,"lock-wait-us",s.waitHist);
    printHist(w.name,"lock-hold-us",s.holdHist);
    Serial.printf("%s timerStartBeforeUs=%llu timerStartAfterUs=%llu periodUs=%llu\n",
      w.name,ull(r.timerBefore),ull(r.timerAfter),ull(w.period));
    if(!w.producer){
        const auto attempts=PoseProbePhase::sum(phase.attempts);
        const bool phaseOk=phase.invalid==0&&phase.advancedAccepted==0&&
          phase.age.count()==r.claimed-r.rejects[0]&&
          phase.interval.count()==attempts&&attempts==r.claimed-r.rejects[0]-r.rejects[1]&&
          PoseProbePhase::sum(phase.rejected)==r.rejects[2];
        Serial.printf("%s phaseOk=%d phaseBytes=%u invalid=%u advancedAccepted=%u\n",
          w.name,int(phaseOk),unsigned(sizeof(phase)),unsigned(phase.invalid),unsigned(phase.advancedAccepted));
        printHist(w.name,"capture-sample-age-us",phase.age);
        printHist(w.name,"capture-commit-clock-us",phase.interval);
        for(unsigned b=0;b<6;++b)
            Serial.printf("%s ageBand=%u attempts=%u advanced=%u commitReject=%u\n",w.name,b,
              unsigned(phase.attempts[b]),unsigned(phase.advanced[b]),unsigned(phase.rejected[b]));
    }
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
    #if ASE_POSE_CAMERA_MODE
    if(!cameraLoad.init()){Serial.println("pose-cross-core camera init failed; no comparison; reboot");return;}
    #endif
    firstUs=nowUs()+500000;
    #if ASE_POSE_CAMERA_MODE
    cameraLoad.start(firstUs); // failure is recorded, not a valid camera comparison
    #endif
    const bool a=xTaskCreatePinnedToCore(worker,prod.name,stackBytes,&prod,1,nullptr,0)==pdPASS;
    const bool bOk=xTaskCreatePinnedToCore(worker,cons.name,stackBytes,&cons,1,nullptr,1)==pdPASS;
    if(!a)completeFailure(0,"task-create",0);
    if(!bOk)completeFailure(1,"task-create",0);
    runStarted=true;
}
void loop(){
    // No application Serial writes until both workers have finished
    // their measurements (or failed to start). Only loop prints.
    if(runStarted&&!printed&&completion.ready()
#if ASE_POSE_CAMERA_MODE
       &&cameraLoad.ready()
#endif
       ){
        printed=true;
        const auto outputUs=nowUs();
        const bool workersOk=!reports[0].errorStage&&!reports[1].errorStage&&
          reports[0].code==ESP_OK&&reports[1].code==ESP_OK;
        Serial.printf("pose-cross-core workersOk=%d lockBytes=%u statsBytes=%u reportBytes=%u gateBytes=%u tickHz=%u firstUs=%llu outputUs=%llu\n",
          int(workersOk),unsigned(sizeof(mux)),unsigned(sizeof(LockStats)),
          unsigned(sizeof(reports)),unsigned(sizeof(completion)),unsigned(configTICK_RATE_HZ),ull(firstUs),ull(outputUs));
        printReport(prod);printReport(cons);
#if ASE_POSE_CAMERA_MODE
        cameraLoad.report();
#endif
    }
    delay(1000);
}
