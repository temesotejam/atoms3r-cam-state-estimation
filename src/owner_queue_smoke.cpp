#include <Arduino.h>
#include "clone_visual_commit.hpp"
#include "clone_owner_mailbox.hpp"
#include "clone_owner_freertos_queue.hpp"
#include "clone_capture_freertos_queue.hpp"
#include "clone_capture_tag_freertos.hpp"
#include "clone_event_wake_freertos.hpp"
#include "clone_timed_worker_freertos.hpp"
#include "clone_publisher_guard_freertos.hpp"
#include "clone_stop_integration.hpp"
#include "clone_live_snapshot_freertos.hpp"
#include "clone_periodic_slot.hpp"
#include "clone_imu_ingress_freertos.hpp"
#include <esp_idf_version.h>
#include <esp_timer.h>
#include <freertos/semphr.h>
// Independent synthetic target smoke, no real camera/IMU/fusion.
struct Reply {
    ase::CloneTicket ticket;
    float row[3][4];
    uint64_t bankSeq;
    unsigned rank;
    bool captured,usable;
};
using Box=ase::CloneOwnerMailbox<ase::CloneVisualSnapshot,Reply,ase::CloneOwnerStaticQueue>;
static Box box;
static ase::CloneCaptureStaticQueue captureQueue;
static ase::CloneCaptureTargetTagGate captureGate;
static ase::CloneLiveTargetMailbox liveMailbox;
static bool liveSnapshotSmoke(){
    using namespace ase;
    using R=CloneLiveReadStatus;
    auto clock=[](){return uint64_t(10005);};
    if(liveMailbox.read(clock,10).valid())return false;
    CloneLiveOutput v{};
    v.epoch=1;v.revision=7;v.anchorUs=9995;v.sampleUs=10000;
    v.q={1,0,0,0};v.status=CloneLiveStatus::ok;
    liveMailbox.publish(v);
    const auto r=liveMailbox.read(clock,5,1);
    const bool ok=r.valid()&&r.value.ageUs==5&&r.value.revision==7&&
        liveMailbox.read(clock,4,1).status==R::stale&&
        liveMailbox.read(clock,5,2).status==R::epoch;
    liveMailbox.publish(CloneLiveOutput{});
    return ok&&!liveMailbox.read(clock,5).valid();
}
// Cross-core live snapshot diagnostic. Synthetic gyro and logical timestamps;
// esp_timer measures API elapsed time only, not CPU cycles or lock hold time.
// All storage is static and never reused after a timeout or task retirement.
static StaticTask_t liveCrossControl;
static StackType_t liveCrossStack[4096/sizeof(StackType_t)];
static StaticSemaphore_t liveCrossGoStorage,liveCrossDoneStorage;
static SemaphoreHandle_t liveCrossGo=nullptr,liveCrossDone=nullptr;
static ase::CloneLiveTargetMailbox liveCrossMailbox;
static constexpr unsigned liveCrossCount=4096;
static bool liveCrossTake(SemaphoreHandle_t s){
    return xSemaphoreTake(s,pdMS_TO_TICKS(2000))==pdTRUE;
}
static ase::CloneLiveOutput liveCrossPattern(unsigned i){
    ase::CloneLiveOutput v{};
    v.epoch=3+i/64;v.revision=i;v.anchorUs=130000+i;
    v.sampleUs=v.anchorUs+5;v.q={1,0,0,0};
    if(i%2)v.q={0,1,0,0};
    v.status=ase::CloneLiveStatus::ok;return v;
}
static bool liveCrossReject(const ase::CloneLiveRead<ase::CloneLiveOutput>& r,
                            ase::CloneLiveReadStatus s){
    return !r.valid()&&r.status==s&&!r.value.valid()&&!r.value.epoch&&
        !r.value.sampleUs&&r.value.q.w==0&&r.value.q.x==0&&
        r.value.q.y==0&&r.value.q.z==0;
}
static bool liveCrossCheckReplay(unsigned phase){
    using namespace ase;
    using R=CloneLiveReadStatus;
    const uint64_t sample=phase<2?105000:115000;
    const uint64_t now=sample+(phase==3?6:5);
    const uint64_t epoch=phase<2?1:2;
    const auto r=liveCrossMailbox.read([=](){return now;},5,phase==4?1:epoch);
    if(phase==1||phase==5)return liveCrossReject(r,R::invalid);
    if(phase==3)return liveCrossReject(r,R::stale);
    if(phase==4)return liveCrossReject(r,R::epoch);
    return r.valid()&&r.value.epoch==epoch&&r.value.revision==phase&&
        r.value.anchorUs==sample-5000&&r.value.sampleUs==sample&&r.value.ageUs==5&&
        std::fabs(r.value.q.w-std::cos(.0025f))<1e-6f&&
        std::fabs(r.value.q.z-std::sin(.0025f))<1e-6f&&
        std::fabs(r.value.q.x)<1e-6f&&std::fabs(r.value.q.y)<1e-6f;
}
static bool liveCrossCheckPattern(const ase::CloneLiveRead<ase::CloneLiveOutput>& r){
    if(!r.valid())return liveCrossReject(r,ase::CloneLiveReadStatus::invalid);
    if(r.value.revision>liveCrossCount)return false;
    const auto v=liveCrossPattern(unsigned(r.value.revision));
    return r.value.epoch==v.epoch&&r.value.anchorUs==v.anchorUs&&
        r.value.sampleUs==v.sampleUs&&r.value.ageUs==200000-v.sampleUs&&
        r.value.q.w==v.q.w&&r.value.q.x==v.q.x&&r.value.q.y==0&&r.value.q.z==0;
}
static void liveCrossReader(void*){
    using namespace ase;
    bool ok=xPortGetCoreID()==0;
    for(unsigned phase=0;ok&&phase<6;++phase){
        ok=liveCrossTake(liveCrossGo)&&liveCrossCheckReplay(phase);
        if(ok)ok=xSemaphoreGive(liveCrossDone)==pdTRUE;
    }
    unsigned valid=0,invalid=0;
    int64_t maxRead=0;
    if(ok)ok=liveCrossTake(liveCrossGo);
    for(unsigned i=0;ok&&i<liveCrossCount;++i){
        const auto begin=esp_timer_get_time();
        const auto r=liveCrossMailbox.read([](){return uint64_t(200000);},200000);
        const auto elapsed=esp_timer_get_time()-begin;
        if(elapsed>maxRead)maxRead=elapsed;
        ok=liveCrossCheckPattern(r);
        if(r.valid())++valid;else ++invalid;
        // Let the idle task run on each core; no wait occurs under the mux.
        if((i%64)==63)vTaskDelay(1);
    }
    if(ok)ok=xSemaphoreGive(liveCrossDone)==pdTRUE;
    if(ok)ok=liveCrossTake(liveCrossGo);
    if(ok){
        const auto r=liveCrossMailbox.read([](){return uint64_t(200000);},200000);
        ok=r.valid()&&r.value.revision==liveCrossCount&&liveCrossCheckPattern(r);
    }
    if(ok){
        Serial.printf("owner_live_cross_reader valid=%u invalid=%u max_read_elapsed_us=%lld\n",
            valid,invalid,static_cast<long long>(maxRead));
        (void)xSemaphoreGive(liveCrossDone);
    }
    // No mailbox or semaphore access after the final acknowledgement.
    vTaskDelete(nullptr);
}
static bool liveCrossSmoke(){
    using namespace ase;
    if(xPortGetCoreID()!=1)return false;
    liveCrossGo=xSemaphoreCreateBinaryStatic(&liveCrossGoStorage);
    liveCrossDone=xSemaphoreCreateBinaryStatic(&liveCrossDoneStorage);
    if(!liveCrossGo||!liveCrossDone||
       !xTaskCreateStaticPinnedToCore(liveCrossReader,"live-cross",
          sizeof(liveCrossStack),nullptr,1,liveCrossStack,&liveCrossControl,0))return false;
    auto step=[](){return xSemaphoreGive(liveCrossGo)==pdTRUE&&liveCrossTake(liveCrossDone);};
    CloneGyroHistory history;
    CloneLifecycle clock;
    const Quat q={1,0,0,0};const Vec3 b={0,0,.2f};
    if(!history.reset(1)||!clock.reset(1)||!clock.advance(100000)||
       !history.push(1,100000,0,0,1.2f)||!history.push(1,105000,0,0,1.2f))return false;
    auto publish=[&](uint64_t revision,uint64_t now){
        const auto v=makeCloneLiveOutput(history,clock,q,b,revision,now,6000,10000);
        liveCrossMailbox.publish(v);return v;
    };
    if(!publish(0,105000).valid()||!step())return false;
    // Immediately invalidate on owner reset, before new epoch has gyro coverage.
    liveCrossMailbox.publish(CloneLiveOutput{});
    if(!history.reset(2)||!clock.reset(2)||!clock.advance(110000)||
       publish(1,110000).valid()||!step())return false;
    if(!history.push(2,110000,0,0,1.2f)||!history.push(2,115000,0,0,1.2f)||
       !publish(2,115000).valid()||!step()||!step()||!step())return false;
    if(!history.push(2,120000,0,0,1.2f,true))return false;
    const auto failed=publish(5,120000);
    if(failed.valid()||failed.historyStatus!=GyroHistoryStatus::gap||!step())return false;
    // Independent burst exercises the real target lock on two cores. Counts
    // are fixed, overlap/validity ratio is scheduler-dependent, not guaranteed.
    liveCrossMailbox.publish(liveCrossPattern(0));
    if(xSemaphoreGive(liveCrossGo)!=pdTRUE)return false;
    int64_t maxWrite=0;
    for(unsigned i=1;i<=liveCrossCount;++i){
        const auto v=i%7?liveCrossPattern(i):CloneLiveOutput{};
        const auto begin=esp_timer_get_time();
        liveCrossMailbox.publish(v);
        const auto elapsed=esp_timer_get_time()-begin;
        if(elapsed>maxWrite)maxWrite=elapsed;
        if((i%64)==0)vTaskDelay(1);
    }
    if(!liveCrossTake(liveCrossDone)||!step())return false;
    Serial.printf("owner_live_cross_detail replay_cases=6 writes=%u reads=%u max_write_elapsed_us=%lld stack=%u tcb=%u sem_storage=%u mailbox=%u\n",
        liveCrossCount,liveCrossCount,static_cast<long long>(maxWrite),
        unsigned(sizeof(liveCrossStack)),unsigned(sizeof(liveCrossControl)),
        unsigned(sizeof(liveCrossGoStorage)+sizeof(liveCrossDoneStorage)),
        unsigned(sizeof(liveCrossMailbox)));
    return true;
}
// Finite 1s periodic test, independent of the burst test above.
// Synthetic gyro is sampled by the publisher itself (not an independent IMU).
// A missed publisher slot therefore also removes a synthetic gyro sample.
struct LivePeriodicStats {
    unsigned calls=0,skipped=0,valid=0,stale=0,invalid=0,history=0,other=0;
    unsigned repeated=0,newSample=0,newRevision=0,maxLateTicks=0;
    uint64_t maxAge=0,maxElapsed=0,lastSample=0,lastRevision=0;
};
static ase::CloneLiveTargetMailbox periodicMailbox;
static StaticTask_t periodicReaderControl;
static StackType_t periodicReaderStack[4096/sizeof(StackType_t)];
static StaticSemaphore_t periodicDoneStorage;
static SemaphoreHandle_t periodicDone=nullptr;
static TickType_t periodicBase=0;
static LivePeriodicStats periodicReaderStats;
static uint64_t periodicNow(){return uint64_t(esp_timer_get_time());}
static void periodicMax(uint64_t& x,uint64_t y){if(y>x)x=y;}
static bool periodicNext(TickType_t& previous,TickType_t period,unsigned limit,
                         LivePeriodicStats& s){
    if(s.calls+s.skipped>=limit)return false;
    xTaskDelayUntil(&previous,period);
    const TickType_t late=xTaskGetTickCount()-previous;
    const auto slot=ase::clonePeriodicSlot(uint32_t(late),uint32_t(period),
                                           limit-s.calls-s.skipped);
    s.skipped+=slot.skipped;
    previous+=TickType_t(slot.skipped)*period;
    if(!slot.execute)return false;
    const unsigned residual=unsigned(late-TickType_t(slot.skipped)*period);
    if(residual>s.maxLateTicks)s.maxLateTicks=residual;
    ++s.calls;return true;
}
// xTaskDelayUntil requires a past/current previous wake, not a future base.
// The common start is at most 100 ticks ahead; unsigned subtraction also
// handles a base crossing tick wrap. If already late, do not wait again.
static void periodicWaitBase(TickType_t base){
    auto now=xTaskGetTickCount();
    const TickType_t ahead=base-now;
    if(ahead&&ahead<=100)xTaskDelayUntil(&now,ahead);
}
static void periodicReader(void*){
    using R=ase::CloneLiveReadStatus;
    auto& s=periodicReaderStats;
    periodicWaitBase(periodicBase);
    auto previous=periodicBase;
    if(xPortGetCoreID()==0){
        while(periodicNext(previous,pdMS_TO_TICKS(1),1000,s)){
            const auto begin=periodicNow();
            const auto r=periodicMailbox.read(periodicNow,10000,1);
            periodicMax(s.maxElapsed,periodicNow()-begin);
            if(r.valid()){
                ++s.valid;periodicMax(s.maxAge,r.value.ageUs);
                if(s.lastSample==r.value.sampleUs)++s.repeated;else ++s.newSample;
                if(s.lastRevision!=r.value.revision)++s.newRevision;
                s.lastSample=r.value.sampleUs;s.lastRevision=r.value.revision;
            }else if(r.status==R::stale)++s.stale;
            else if(r.status==R::invalid)++s.invalid;
            else ++s.other;
        }
    }
    (void)xSemaphoreGive(periodicDone);
    vTaskDelete(nullptr); // no further access to shared stats/storage
}
static bool livePeriodicSmoke(){
    using namespace ase;
    // This diagnostic is intentionally unsupported on coarse tick builds.
    if(configTICK_RATE_HZ!=1000||sizeof(TickType_t)!=4||xPortGetCoreID()!=1){
        Serial.printf("owner_live_periodic UNSUPPORTED tick_hz=%u\n",unsigned(configTICK_RATE_HZ));
        return false;
    }
    periodicDone=xSemaphoreCreateBinaryStatic(&periodicDoneStorage);
    periodicBase=xTaskGetTickCount()+pdMS_TO_TICKS(100);
    if(!periodicDone||!xTaskCreateStaticPinnedToCore(periodicReader,"live-periodic",
        sizeof(periodicReaderStack),nullptr,1,periodicReaderStack,&periodicReaderControl,0))return false;
    LivePeriodicStats s;
    periodicWaitBase(periodicBase);
    auto previous=periodicBase;
    CloneGyroHistory history;CloneLifecycle clock;
    if(!history.reset(1)||!clock.reset(1))return false;
    uint64_t origin=0;bool injected1=false,injected2=false;
    while(periodicNext(previous,pdMS_TO_TICKS(5),200,s)){
        const auto begin=periodicNow();
        // Warm start with explicitly synthetic historical samples; thereafter
        // sample only on actual execution. No fabricated samples after stalls.
        if(!origin){
            if(begin<=35000)return false;
            origin=begin-35000;
            for(unsigned i=0;i<7;++i)
                if(!history.push(1,origin+5000*i,0,0,1.2f))return false;
        }
        if(!history.push(1,begin,0,0,1.2f)||!clock.advance(begin-35000))return false;
        const float a=float(begin-35000-origin)*.5e-6f;
        const Quat q={std::cos(a),0,0,std::sin(a)};
        const Vec3 bias={0,0,.2f};
        const auto v=makeCloneLiveOutput(history,clock,q,bias,s.calls,periodicNow(),7000,10000);
        periodicMailbox.publish(v); // publish failures too
        periodicMax(s.maxElapsed,periodicNow()-begin);
        if(v.valid())++s.valid;
        else if(v.status==CloneLiveStatus::history)++s.history;
        else if(v.status==CloneLiveStatus::stale_sample)++s.stale;
        else ++s.other;
        // Inject two bounded task stalls, without busy-waiting or logging.
        if(!injected1&&s.calls+s.skipped>=60){injected1=true;vTaskDelay(pdMS_TO_TICKS(12));}
        if(!injected2&&s.calls+s.skipped>=120){injected2=true;vTaskDelay(pdMS_TO_TICKS(12));}
    }
    if(xSemaphoreTake(periodicDone,pdMS_TO_TICKS(2000))!=pdTRUE)return false;
    const auto& r=periodicReaderStats;
    Serial.printf("owner_live_periodic_pub tick_hz=%u calls=%u skipped=%u valid=%u history=%u stale=%u other=%u max_residual_ticks=%u max_elapsed_us=%llu\n",
        unsigned(configTICK_RATE_HZ),s.calls,s.skipped,s.valid,s.history,s.stale,s.other,
        s.maxLateTicks,static_cast<unsigned long long>(s.maxElapsed));
    Serial.printf("owner_live_periodic_read calls=%u skipped=%u valid=%u stale=%u invalid=%u other=%u repeated=%u new_sample=%u new_revision=%u max_age_us=%llu max_residual_ticks=%u max_elapsed_us=%llu stack=%u\n",
        r.calls,r.skipped,r.valid,r.stale,r.invalid,r.other,r.repeated,r.newSample,r.newRevision,
        static_cast<unsigned long long>(r.maxAge),r.maxLateTicks,
        static_cast<unsigned long long>(r.maxElapsed),unsigned(sizeof(periodicReaderStack)));
    // Structural checks only: real-time rates/latency are measurements, not
    // unconditional guarantees. Initial invalid reads are counted separately.
    return s.calls+s.skipped==200&&r.calls+r.skipped==1000&&
        s.valid+s.history+s.stale+s.other==s.calls&&
        r.valid+r.stale+r.invalid+r.other==r.calls&&r.newSample+r.repeated==r.valid&&
        s.valid>0&&r.valid>0&&r.maxAge<=10000&&r.other==0&&injected1&&injected2;
}
// Independent synthetic IMU producer, owner replay at 200 Hz. The 400 Hz
// schedule alternates 2/3 ticks (mean 2.5 ms); actual sample times are measured.
// Each skipped acquisition slot advances the sequence, never fabricates gyro.
struct IngressTargetCase {
    ase::CloneImuTargetIngress<16> queue;
    StaticTask_t control;
    StackType_t stack[4096/sizeof(StackType_t)];
    StaticSemaphore_t doneStorage;
    SemaphoreHandle_t done=nullptr;
    TickType_t base=0;
    unsigned rate=0,attempts=0,skipped=0,sent=0,full=0;
    uint64_t maxSend=0;
    bool coreOk=false;
};
static IngressTargetCase ingressCases[2];
static unsigned ingressOffset(unsigned rate,unsigned slot){
    return rate==400?5*slot/2:5*slot;
}
static unsigned ingressDue(unsigned rate,unsigned elapsed){
    return rate==400?(2*elapsed+1)/5:elapsed/5;
}
static void ingressProducer(void* arg){
    auto& c=*static_cast<IngressTargetCase*>(arg);
    c.coreOk=xPortGetCoreID()==0;
    periodicWaitBase(c.base);
    auto previous=c.base;
    unsigned slot=0;
    while(c.coreOk&&slot<c.rate){
        const unsigned next=slot+1;
        xTaskDelayUntil(&previous,ingressOffset(c.rate,next)-ingressOffset(c.rate,slot));
        const unsigned elapsed=unsigned(xTaskGetTickCount()-c.base);
        const unsigned due=ingressDue(c.rate,elapsed);
        if(due<next){c.coreOk=false;break;}
        if(due>c.rate){c.skipped+=c.rate-slot;break;}
        c.skipped+=due-next;slot=due;
        previous=c.base+ingressOffset(c.rate,slot);
        const unsigned boundary=c.rate/2;
        const uint64_t epoch=slot>=boundary?2:1;
        const uint64_t seq=epoch==2?slot-boundary+1:slot;
        const auto now=periodicNow();
        const ase::CloneImuRecord v{epoch,seq,now,{0,0,1.2f},false};
        ++c.attempts;
        if(c.queue.send(v))++c.sent;else ++c.full;
        periodicMax(c.maxSend,periodicNow()-now);
    }
    (void)xSemaphoreGive(c.done);
    vTaskDelete(nullptr); // no later access to case; static storage never reused
}
static bool ingressPeriodicSmoke(IngressTargetCase& c,unsigned rate){
    using namespace ase;
    using H=GyroHistoryStatus;
    if(configTICK_RATE_HZ!=1000||sizeof(TickType_t)!=4||xPortGetCoreID()!=1)return false;
    c.rate=rate;
    c.done=xSemaphoreCreateBinaryStatic(&c.doneStorage);
    c.base=xTaskGetTickCount()+100;
    const auto origin=periodicNow();
    CloneGyroHistory history;CloneImuHistoryIngress ingress;CloneLifecycle clock;
    if(!c.done||!ingress.reset(history,1)||!clock.reset(1))return false;
    if(!xTaskCreateStaticPinnedToCore(ingressProducer,"imu-ingress",
        sizeof(c.stack),&c,1,c.stack,&c.control,0))return false;
    unsigned dequeued=0,accepted=0,epochRejected=0,seqRejected=0,sampleRejected=0,broken=0;
    unsigned valid=0,gap=0,historyBad=0,stale=0,other=0,capHit=0,epoch=1;
    uint64_t maxDrain=0,maxAge=0;
    float maxError=0;
    bool injected12=false,injected60=false,ok=true;
    auto drain=[&](){
        const auto begin=periodicNow();
        const auto d=ingress.drain(c.queue,history,8);
        periodicMax(maxDrain,periodicNow()-begin);
        dequeued+=d.dequeued;accepted+=d.accepted;epochRejected+=d.epochRejected;
        seqRejected+=d.sequenceRejected;sampleRejected+=d.sampleRejected;broken+=d.broken;
        if(d.dequeued==8)++capHit; // budget hit, not necessarily backlog
    };
    LivePeriodicStats schedule;
    periodicWaitBase(c.base);
    auto previous=c.base;
    while(periodicNext(previous,5,200,schedule)){
        if(epoch==1&&unsigned(previous-c.base)>=500){
            if(!ingress.reset(history,2)||!clock.reset(2)){ok=false;break;}
            epoch=2;
        }
        drain();
        uint64_t latest=0;
        // Exact synthetic anchor: tests replay, NOT recovery of a real fused state.
        if(history.latestTime(epoch,latest)!=H::ok||latest<=origin+15000){
            ++historyBad;
        }else{
            const uint64_t anchor=latest-15000;
            if(!clock.advance(anchor)){ok=false;break;}
            const float a=float(anchor-origin)*.5e-6f;
            const auto v=makeCloneLiveOutput(history,clock,{std::cos(a),0,0,std::sin(a)},
                {0,0,.2f},schedule.calls,periodicNow(),7000,10000);
            if(v.valid()){
                ++valid;periodicMax(maxAge,v.ageUs);
                const float truth=float(v.sampleUs-origin)*.5e-6f;
                const float e=std::fabs(v.q.w-std::cos(truth))+std::fabs(v.q.z-std::sin(truth))
                    +std::fabs(v.q.x)+std::fabs(v.q.y);
                if(e>maxError)maxError=e;
            }else if(v.status==CloneLiveStatus::history){
                if(v.historyStatus==H::gap)++gap;else ++historyBad;
            }else if(v.status==CloneLiveStatus::stale_sample)++stale;
            else ++other;
        }
        if(!injected12&&schedule.calls+schedule.skipped>=40){
            injected12=true;vTaskDelay(pdMS_TO_TICKS(12));
        }
        if(!injected60&&schedule.calls+schedule.skipped>=130){
            injected60=true;vTaskDelay(pdMS_TO_TICKS(60));
        }
    }
    // Completion synchronizes producer statistics. Never inspect them on timeout.
    if(xSemaphoreTake(c.done,pdMS_TO_TICKS(2000))!=pdTRUE)return false;
    // At most 16 residual records; producer is no longer accessing the queue.
    drain();drain();
    CloneImuRecord residual{};
    const bool empty=!c.queue.receive(residual);
    Serial.printf("owner_imu_ingress rate=%u attempts=%u skipped=%u sent=%u full=%u dequeued=%u accepted=%u epoch_reject=%u seq_reject=%u sample_reject=%u broken=%u cap_hit=%u max_send_us=%llu max_drain_us=%llu queue=%u stack=%u\n",
        rate,c.attempts,c.skipped,c.sent,c.full,dequeued,accepted,epochRejected,seqRejected,
        sampleRejected,broken,capHit,(unsigned long long)c.maxSend,(unsigned long long)maxDrain,
        unsigned(sizeof(c.queue)),unsigned(sizeof(c.stack)));
    Serial.printf("owner_imu_ingress_replay rate=%u calls=%u skipped=%u valid=%u gap=%u history=%u stale=%u other=%u max_age_us=%llu max_component_l1=%.8f\n",
        rate,schedule.calls,schedule.skipped,valid,gap,historyBad,stale,other,
        (unsigned long long)maxAge,double(maxError));
    // Only structural conservation and synthetic replay correctness, no timing guarantee.
    return ok&&empty&&c.coreOk&&c.attempts+c.skipped==rate&&c.sent+c.full==c.attempts&&
        dequeued==c.sent&&accepted+epochRejected+seqRejected+sampleRejected==dequeued&&
        !seqRejected&&!sampleRejected&&schedule.calls+schedule.skipped==200&&
        valid+gap+historyBad+stale+other==schedule.calls&&valid>0&&!other&&
        maxAge<=10000&&maxError<1e-4f&&epoch==2&&injected12&&injected60;
}
static bool captureSmoke(){
    ase::CloneCaptureTag t{};ase::CloneCaptureNotice n{},got{};
    return captureQueue.init()&&captureGate.readyToConfigure()&&
        captureGate.activate({1,1,100})&&captureGate.beginCapture(t)&&
        captureGate.requestChange()&&!captureGate.readyToConfigure()&&
        !captureGate.finishCapture(1,100,100,n)&&captureGate.readyToConfigure()&&
        captureGate.activate({1,2,200})&&captureGate.beginCapture(t)&&
        captureGate.finishCapture(2,200,201,n)&&captureQueue.overwrite(n)&&
        captureGate.beginCapture(t)&&captureGate.finishCapture(3,210,211,n)&&
        captureQueue.overwrite(n)&&captureQueue.receive(got)&&got.seq==3&&got.cal==2&&
        !captureQueue.receive(got);
}
static bool smoke(){
    ase::CloneVisualSnapshot r{},got{};
    Reply a{},out{};
    r.ticket={1,1,100000,0,0,0,1};
    a.ticket=r.ticket;a.bankSeq=1;a.captured=true;
    return box.init()&&box.reset(1)&&box.dispatch(r,100000,105000,true)&&
        box.receive(got)&&ase::cloneSameTicket(got.ticket,r.ticket)&&
        box.expire(150001)&&box.reply(a)&&
        box.poll(149999,out)==Box::Poll::retry_clock&&
        box.poll(151000,out)==Box::Poll::drained&&out.bankSeq==1&&
        box.state()==Box::State::idle;
}
// Dedicated task reserves notification slot 0; no assumptions about Arduino loop task.
static StaticTask_t wakeControl;
static StackType_t wakeStack[4096/sizeof(StackType_t)];
// Dedicated synthetic target smoke: actual task wait/clock, fake payload/ACK failure.
// It deliberately does not own real camera leases or the production mailbox.
struct TimedSmokeReq { unsigned id; };
struct TimedSmokeAck { unsigned id; };
struct TimedSmokeBox {
    unsigned sends=0; bool ready=true;
    bool receive(TimedSmokeReq& r){if(!ready)return false;ready=false;r={7};return true;}
    bool reply(const TimedSmokeAck& a){++sends;return a.id==7&&sends==3;}
};
static bool timedWakeSmoke(){
    using namespace ase;
    using B=CloneWakeBits;
    using A=CloneTimedAction;
    const auto self=xTaskGetCurrentTaskHandle();
    CloneWorkerPump<TimedSmokeReq,TimedSmokeAck> pump;
    CloneAckRetry retry;
    TimedSmokeBox fake;
    unsigned processed=0,notifies=0,waits=0;
    uint32_t bits=0;
    uint64_t maxLate=0;
    auto clock=[](){return uint64_t(esp_timer_get_time());};
    auto process=[&](TimedSmokeReq r){++processed;return TimedSmokeAck{r.id};};
    auto notify=[&](uint32_t b){++notifies;return cloneWakeTask(self,b);};
    auto step=[&](){return stepTimedCloneWorker(retry,pump,fake,process,notify,clock,2000);};
    if(cloneWaitWake(0,bits)||step().action!=A::ran||!pump.pending()||
       fake.sends!=1||!cloneWakeTask(self,B::request))return false;
    // Ordinary request notification must survive the non-notification wait.
    for(unsigned i=0;i<32&&pump.pending();++i){
        const uint64_t before=clock();
        const auto plan=cloneTimedWait(retry,true,before,configTICK_RATE_HZ,2);
        if(!plan.valid||plan.notification||!cloneExecuteTimedWait(plan,bits)||bits)return false;
        ++waits;
        const uint64_t due=retry.due, now=clock();
        const unsigned sends=fake.sends;
        const auto result=step();
        if(result.action==A::fault)return false;
        if(result.action==A::wait_retry){
            if(fake.sends!=sends)return false;
        }else{
            if(fake.sends!=sends+1)return false;
            // now is a lower bound on actual step start, not an exact timestamp.
            if(now>=due&&now-due>maxLate)maxLate=now-due;
        }
    }
    if(pump.pending()||retry.due||fake.sends!=3||processed!=1||notifies!=1)return false;
    const auto plan=cloneTimedWait(retry,false,clock(),configTICK_RATE_HZ,2);
    const bool ok=plan.valid&&plan.notification&&cloneExecuteTimedWait(plan,bits)&&
        bits==(B::request|B::ack)&&!cloneWaitWake(0,bits);
    Serial.printf("owner_timed_wake_detail sends=%u waits=%u late_lower_us=%llu tick_hz=%u\\n",
        fake.sends,waits,(unsigned long long)maxLate,unsigned(configTICK_RATE_HZ));
    return ok;
}
// Real IDF queue/tag/notification APIs, synthetic capture times and one task.
// Close is injected synchronously at three boundaries; no cross-core claim.
struct PublisherSmokeEndpoint {
    ase::CloneCaptureStaticQueue* queue;
    TaskHandle_t owner;
};
static PublisherSmokeEndpoint publisherEndpoint{};
static ase::ClonePublisherTargetGuard<PublisherSmokeEndpoint> publisherGate;
static bool publisherSmoke(){
    using namespace ase;
    const auto self=xTaskGetCurrentTaskHandle();
    uint32_t bits=0;
    CloneCaptureNotice got{};
    // Reuse the initialized diagnostic queue and tag from captureSmoke().
    if(captureGate.snapshot().epoch!=1||captureQueue.receive(got)||
       cloneWaitWake(0,bits))return false;
    publisherEndpoint={&captureQueue,self};
    for(unsigned phase=0;phase<3;++phase){
        // Synthetic reconfiguration between independent cases, NOT a
        // requirement to change the shared camera tag on subscriber stop.
        const uint64_t epoch=2+phase, start=300+100*phase;
        if(!captureGate.requestChange()||!captureGate.readyToConfigure()||
           !captureGate.activate({epoch,1,start})||
           !publisherGate.attach(publisherEndpoint))return false;
        bool rejected=false;
        if(!publisherGate.withPublisher([&](PublisherSmokeEndpoint&){
            CloneCaptureTag tag{};
            CloneCaptureNotice invalid{};
            rejected=captureGate.beginCapture(tag)&&
                !captureGate.finishCapture(0,start,start,invalid);
        })||!rejected||captureQueue.receive(got)||cloneWaitWake(0,bits))return false;
        for(unsigned frame=1;frame<=2;++frame){
            bool check=true, delivered=false;
            const bool admitted=publisherGate.withPublisher([&](PublisherSmokeEndpoint& e){
                CloneCaptureTag tag{};
                CloneCaptureNotice n{};
                if(!captureGate.beginCapture(tag)||
                   !captureGate.finishCapture(10*phase+frame,start+frame,start+frame,n))
                    return;
                // Synthetic owner close: after finish, after queue, or after notify.
                // Admission must remain held through all three boundaries.
                auto closeAt=[&](unsigned point){
                    if(frame==2&&phase==point){
                        publisherGate.close();
                        check=check&&!publisherGate.publisherQuiescent()&&
                            !publisherGate.detach();
                    }
                };
                closeAt(0);
                auto r=clonePublishThenWake(CloneWakeBits::capture,[&]{
                    const bool published=e.queue->overwrite(n);
                    closeAt(1);
                    return published;
                },[&](uint32_t b){return cloneWakeTask(e.owner,b);});
                closeAt(2);
                delivered=r.published&&r.notified;
            });
            if(!admitted||!check||!delivered)return false;
        }
        // Tag still active, but subscriber closed. Drain latest-only notice
        // and the coalesced notification before detaching the endpoint.
        if(!publisherGate.publisherQuiescent()||
           publisherGate.withPublisher([](PublisherSmokeEndpoint&){})||
           captureGate.snapshot().epoch!=epoch||
           !captureQueue.receive(got)||got.epoch!=epoch||got.cal!=1||
           got.seq!=10*phase+2||captureQueue.receive(got)||
           !cloneWaitWake(0,bits)||bits!=CloneWakeBits::capture||
           cloneWaitWake(0,bits)||publisherGate.detach()!=&publisherEndpoint)
            return false;
    }
    Serial.printf("owner_publisher_detail cases=3 guard=%u endpoint=%u mux_policy=%u\n",
        unsigned(sizeof(publisherGate)),unsigned(sizeof(publisherEndpoint)),
        unsigned(sizeof(CloneCaptureTagSpinLock)));
    return true;
}
// Cross-core synthetic diagnostic. Two binary semaphores are reserved for
// the test handshake, independent of the owner's real capture notification.
// Storage lives for the entire firmware run; no reuse after task deletion.
static StaticTask_t publisherCrossControl;
static StackType_t publisherCrossStack[4096/sizeof(StackType_t)];
static StaticSemaphore_t publisherToWorkerStorage, publisherToOwnerStorage;
static SemaphoreHandle_t publisherToWorker=nullptr, publisherToOwner=nullptr;
static TickType_t publisherCrossTimeout(){return pdMS_TO_TICKS(2000);}
static bool publisherCrossTake(SemaphoreHandle_t sem){
    return xSemaphoreTake(sem,publisherCrossTimeout())==pdTRUE;
}
static void publisherCrossWorker(void*){
    using namespace ase;
    if(xPortGetCoreID()==0){
        for(unsigned phase=0;phase<3;++phase){
            if(!publisherCrossTake(publisherToWorker))break; // start
            bool delivered=false;
            const bool admitted=publisherGate.withPublisher([&](PublisherSmokeEndpoint& e){
                CloneCaptureTag tag{};
                CloneCaptureNotice n{};
                const uint64_t t=600+phase;
                if(!captureGate.beginCapture(tag)||
                   !captureGate.finishCapture(31+phase,t,t,n))return;
                // Owner cannot resume us until it has closed the gate.
                // No spinlock is held during these diagnostic waits.
                auto pauseAt=[&](unsigned point){
                    return phase!=point||
                        (xSemaphoreGive(publisherToOwner)==pdTRUE&&
                         publisherCrossTake(publisherToWorker));
                };
                if(!pauseAt(0))return;
                if(!e.queue->overwrite(n)||!pauseAt(1))return;
                if(!cloneWakeTask(e.owner,CloneWakeBits::capture)||!pauseAt(2))return;
                delivered=true;
            });
            // Only success sends completion; any failure makes owner time out.
            // The callback and its guard release are already complete here.
            if(!admitted||!delivered||xSemaphoreGive(publisherToOwner)!=pdTRUE)break;
        }
    }
    // No endpoint/owner access after final completion; static task storage
    // is never reused, even while the idle task finishes deletion.
    vTaskDelete(nullptr);
}
static bool publisherCrossSmoke(){
    using namespace ase;
    if(xPortGetCoreID()!=1)return false;
    CloneCaptureNotice got{};
    uint32_t bits=0;
    const auto tag=captureGate.snapshot();
    if(tag.epoch!=4||captureQueue.receive(got)||cloneWaitWake(0,bits))return false;
    publisherEndpoint={&captureQueue,xTaskGetCurrentTaskHandle()};
    publisherToWorker=xSemaphoreCreateBinaryStatic(&publisherToWorkerStorage);
    publisherToOwner=xSemaphoreCreateBinaryStatic(&publisherToOwnerStorage);
    if(!publisherToWorker||!publisherToOwner||
       !xTaskCreateStaticPinnedToCore(publisherCrossWorker,"pub-cross",
          sizeof(publisherCrossStack),nullptr,1,publisherCrossStack,
          &publisherCrossControl,0))return false;
    for(unsigned phase=0;phase<3;++phase){
        if(!publisherGate.attach(publisherEndpoint)||
           xSemaphoreGive(publisherToWorker)!=pdTRUE||
           !publisherCrossTake(publisherToOwner))return false; // checkpoint
        publisherGate.close();
        // Producer is admitted on the other core but paused outside the mux.
        // Closing cannot retire its endpoint, and no new admission is allowed.
        if(publisherGate.publisherQuiescent()||publisherGate.detach()||
           publisherGate.withPublisher([](PublisherSmokeEndpoint&){}))return false;
        if(xSemaphoreGive(publisherToWorker)!=pdTRUE||
           !publisherCrossTake(publisherToOwner))return false; // completion
        // Producer no longer accesses the endpoint. The capture notification
        // has not been consumed by either handshake semaphore.
        if(!publisherGate.publisherQuiescent()||
           !captureQueue.receive(got)||got.seq!=31+phase||
           got.epoch!=tag.epoch||got.cal!=tag.cal||
           captureQueue.receive(got)||
           !cloneWaitWake(0,bits)||bits!=CloneWakeBits::capture||
           cloneWaitWake(0,bits)||
           captureGate.snapshot().epoch!=tag.epoch||
           publisherGate.detach()!=&publisherEndpoint)return false;
    }
    Serial.printf("owner_publisher_cross_detail cases=3 owner_core=1 publisher_core=0 stack=%u tcb=%u sem_storage=%u sem_handles=%u\n",
        unsigned(sizeof(publisherCrossStack)),unsigned(sizeof(publisherCrossControl)),
        unsigned(sizeof(publisherToWorkerStorage)+sizeof(publisherToOwnerStorage)),
        unsigned(sizeof(publisherToWorker)+sizeof(publisherToOwner)));
    return true;
}
// Same-core retirement diagnostic for the audited IDF 4.4.7 path.
// Static storage is deliberately NEVER reused, even on PASS. No ISR,
// third-party sender, resume call, or production camera is part of this test.
#if ESP_IDF_VERSION == ESP_IDF_VERSION_VAL(4, 4, 7) && INCLUDE_eTaskGetState == 1 && INCLUDE_vTaskSuspend == 1
using IntegrationTx=ase::CloneOwnerTransaction<ase::CloneOwnerStaticQueue>;
using IntegrationGuard=ase::ClonePublisherTargetGuard<int>;
using IntegrationStop=ase::CloneStopIntegration<IntegrationGuard,IntegrationTx>;
static IntegrationTx integrationTx;
static IntegrationGuard integrationGuard;
static IntegrationStop integrationStop(integrationGuard,integrationTx);
static int integrationEndpoint=7;
static TaskHandle_t integrationOwner=nullptr;
static StaticTask_t integrationWorkerControl;
static StackType_t integrationWorkerStack[4096/sizeof(StackType_t)];
static ase::CloneUpdateScratch integrationScratch{};
static ase::CloneCovariance integrationP{};
static ase::CloneCorrection integrationCorrection{};
static ase::ClonePairInnovationDiagnostic integrationDiagnostic{};
static void integrationWorker(void*){
    using namespace ase;
    {
        CloneWorkerPump<CloneVisualSnapshot,CloneOwnerReply> pump;
        using S=decltype(pump)::Step;
        const auto step=pump.step(integrationTx.mailbox,[](const CloneVisualSnapshot& req){
            CloneOwnerReply ack{};ack.ticket=req.ticket;ack.captured=true;return ack;
        });
        if(xPortGetCoreID()==1&&step==S::completed&&
           cloneWakeTask(integrationOwner,CloneWakeBits::ack)){
            // After ACK send AND notify epilogue, wait for owner permission.
            while(!integrationStop.workerDrain().workerMayFinish(pump))vTaskDelay(1);
            (void)integrationStop.workerDrain().workerPublishQuiescent(pump);
        }
    }
    // No pipeline access past this boundary; only this task suspends itself.
    // It cannot migrate or be resumed by any diagnostic participant.
    for(;;)vTaskSuspend(nullptr);
}
static bool integrationSmoke(){
    using namespace ase;
    using E=OwnerVisualEvent;
    if(xPortGetCoreID()!=1)return false;
    integrationOwner=xTaskGetCurrentTaskHandle();
    CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
    CloneLifecycle clock;unsigned n=6;uint64_t rev=0;
    CloneVisualLinearization l{};
    for(unsigned j=0;j<6;++j)integrationP.p[j][j]=.02f;
    for(unsigned j=0;j<3;++j)l.c[j][j]=l.d[j][j]=1;
    uint32_t bits=0;
    if(cloneWaitWake(0,bits)||!integrationTx.mailbox.init()||
       !integrationTx.reset(1,m,integrationP,n,clock)||!clock.advance(100000)||
       !integrationGuard.attach(integrationEndpoint)||!integrationStop.ownerMayDispatch()||
       !integrationTx.dispatch(1,1,100000,105000,true,rev,1,l,m,integrationP,n,clock))return false;
    // Stop while a synthetic publisher is admitted; no real camera access.
    bool began=false;
    if(!integrationGuard.withPublisher([&](int&){
        began=integrationStop.ownerBegin(m,integrationP,n,clock)&&
            !integrationGuard.publisherQuiescent()&&!integrationStop.ownerDetach();
    })||!began||!integrationGuard.publisherQuiescent()||
       integrationGuard.withPublisher([](int&){}))return false;
    const auto worker=xTaskCreateStaticPinnedToCore(integrationWorker,"stop-worker",
        sizeof(integrationWorkerStack),nullptr,1,integrationWorkerStack,
        &integrationWorkerControl,1);
    if(!worker)return false;
    const int64_t start=esp_timer_get_time();
    bool drained=false,permitted=false,ackWake=false;
    // Real timeout clock; synthetic estimator timestamps, not timing data.
    while(esp_timer_get_time()-start<2000000){
        if(cloneWaitWake(0,bits)){
            if(bits!=CloneWakeBits::ack||ackWake)return false;
            ackWake=true;
        }
        if(!drained){
            const auto e=integrationStop.ownerPoll(110000,rev,1,m,integrationP,n,clock,
                30.f,.5f,1.f,integrationScratch,integrationCorrection,integrationDiagnostic);
            if(e==E::drained)drained=true;
            else if(e!=E::none)return false;
        }
        if(drained&&!permitted)permitted=integrationStop.ownerTryPermit();
        if(permitted&&integrationStop.workerDrain().ownerWorkerQuiescent()&&
           eTaskGetState(worker)==eSuspended)break;
        vTaskDelay(1);
    }
    // The owner is pinned to the SAME core as worker. A sampled state alone
    // is not sufficient in general; here no other party can resume worker.
    // ACK may have arrived after the last poll above; drain it exactly once.
    if(cloneWaitWake(0,bits)){
        if(bits!=CloneWakeBits::ack||ackWake)return false;
        ackWake=true;
    }
    if(!drained||!permitted||!ackWake||
       !integrationStop.workerDrain().ownerWorkerQuiescent()||
       eTaskGetState(worker)!=eSuspended||xPortGetCoreID()!=1){
        integrationStop.ownerTimeout();return false;
    }
    // No independent notification sender was created. The guard is closed,
    // worker epilogue finished, and the sole owner has consumed the ACK wake.
    if(!integrationStop.ownerConfirmSendersStopped()||
       !integrationStop.ownerConfirmPipelineFinished()||
       integrationStop.ownerDetach()||rev!=0||n!=6||!clock.advance(105000))return false;
    // IDF 4.4.7 tasks.c: a non-running same-core pinned task takes xFreeNow.
    // No other code holds the handle; never query the deleted handle again.
    vTaskDelete(worker);
    if(!integrationStop.ownerConfirmOsRetired()||
       integrationStop.ownerDetach()!=&integrationEndpoint||
       integrationStop.ownerDetach())return false;
    Serial.printf("owner_stop_integration_detail core=1 stack=%u tcb=%u coordinator=%u tx=%u scratch=%u covariance=%u correction=%u diagnostic=%u guard=%u endpoint=%u owner_handle=%u\n",
        unsigned(sizeof(integrationWorkerStack)),unsigned(sizeof(integrationWorkerControl)),
        unsigned(sizeof(integrationStop)),unsigned(sizeof(integrationTx)),
        unsigned(sizeof(integrationScratch)),unsigned(sizeof(integrationP)),
        unsigned(sizeof(integrationCorrection)),unsigned(sizeof(integrationDiagnostic)),
        unsigned(sizeof(integrationGuard)),unsigned(sizeof(integrationEndpoint)),
        unsigned(sizeof(integrationOwner)));
    return true;
}
#else
static bool integrationSmoke(){
    Serial.println("owner_stop_integration unsupported SDK or config; no retirement proof");
    return false;
}
#endif
static void wakeSmoke(void*){
    using B=ase::CloneWakeBits;
    const auto self=xTaskGetCurrentTaskHandle();
    uint32_t bits=99;
    const bool ok=!ase::cloneWaitWake(0,bits)&&bits==0&&
        !ase::cloneWakeTask(nullptr,B::capture)&&!ase::cloneWakeTask(self,0)&&
        ase::cloneWakeTask(self,B::capture)&&ase::cloneWakeTask(self,B::ack)&&
        ase::cloneWaitWake(0,bits)&&bits==(B::capture|B::ack)&&
        !ase::cloneWaitWake(0,bits)&&bits==0&&
        ase::cloneWakeTask(self,B::request)&&
        !ase::cloneWaitWake(portMAX_DELAY,bits)&&bits==0&&
        ase::cloneWaitWake(0,bits)&&bits==B::request;
    Serial.printf("owner_wake_smoke %s\n",ok?"PASS":"FAIL");
    const bool timed=ok&&timedWakeSmoke();
    Serial.printf("owner_timed_wake_smoke %s\n",timed?"PASS":"FAIL");
    const bool publisher=timed&&publisherSmoke();
    Serial.printf("owner_publisher_smoke %s\n",publisher?"PASS":"FAIL");
    if(publisher){
        const bool cross=publisherCrossSmoke();
        Serial.printf("owner_publisher_cross_smoke %s\n",cross?"PASS":"FAIL");
        if(!cross){
            // Failure is not proof of quiescence. Keep endpoint, queues and
            // notification target alive; do not delete the receiving task.
            publisherGate.close();
            for(;;)vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
    if(publisher){
        const bool integrated=integrationSmoke();
        Serial.printf("owner_stop_integration_smoke %s\n",integrated?"PASS":"FAIL");
        if(!integrated){
            // A failed diagnostic is not proof of retirement. Keep the
            // notification target and all static objects alive.
            for(;;)vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
    const bool liveCross=liveCrossSmoke();
    Serial.printf("owner_live_cross_smoke %s\n",liveCross?"PASS":"FAIL");
    const bool periodic=livePeriodicSmoke();
    Serial.printf("owner_live_periodic_smoke %s\n",periodic?"PASS":"FAIL");
    const bool ingress200=ingressPeriodicSmoke(ingressCases[0],200);
    Serial.printf("owner_imu_ingress_200 %s\n",ingress200?"PASS":"FAIL");
    const bool ingress400=ingressPeriodicSmoke(ingressCases[1],400);
    Serial.printf("owner_imu_ingress_400 %s\n",ingress400?"PASS":"FAIL");
    vTaskDelete(nullptr);
}
void setup(){
    Serial.begin(115200);
    const bool live=liveSnapshotSmoke();
    Serial.printf("owner_live_snapshot_smoke %s mailbox=%u\n",live?"PASS":"FAIL",unsigned(sizeof(liveMailbox)));
    const bool ok=smoke()&&captureSmoke();
    Serial.printf("capture gate=%u queue=%u\n",unsigned(sizeof(captureGate)),unsigned(sizeof(captureQueue)));
    Serial.printf("owner_queue_smoke %s request=%u reply=%u queue_control=%u mailbox=%u\n",
        ok?"PASS":"FAIL",unsigned(sizeof(ase::CloneVisualSnapshot)),unsigned(sizeof(Reply)),
        unsigned(sizeof(StaticQueue_t)),unsigned(sizeof(Box)));
    // ESP-IDF xTaskCreateStatic stack depth is in bytes, not vanilla FreeRTOS words.
    if(!xTaskCreateStaticPinnedToCore(wakeSmoke,"wake-smoke",sizeof(wakeStack),nullptr,1,wakeStack,&wakeControl,1))
        Serial.println("owner_wake_smoke CREATE FAIL");
}
void loop(){delay(1000);}
