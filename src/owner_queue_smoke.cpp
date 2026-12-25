#include <Arduino.h>
#include "clone_visual_commit.hpp"
#include "clone_owner_mailbox.hpp"
#include "clone_owner_freertos_queue.hpp"
#include "clone_capture_freertos_queue.hpp"
#include "clone_capture_tag_freertos.hpp"
#include "clone_event_wake_freertos.hpp"
#include "clone_timed_worker_freertos.hpp"
#include "clone_publisher_guard_freertos.hpp"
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
    vTaskDelete(nullptr);
}
void setup(){
    Serial.begin(115200);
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
