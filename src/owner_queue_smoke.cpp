#include <Arduino.h>
#include "clone_visual_commit.hpp"
#include "clone_owner_mailbox.hpp"
#include "clone_owner_freertos_queue.hpp"
#include "clone_capture_freertos_queue.hpp"
#include "clone_capture_tag_freertos.hpp"
#include "clone_event_wake_freertos.hpp"
#include "clone_timed_worker_freertos.hpp"
#include <esp_timer.h>
// Independent synthetic target smoke, no camera/IMU/fusion or task concurrency.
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
    if(!xTaskCreateStatic(wakeSmoke,"wake-smoke",sizeof(wakeStack),nullptr,1,wakeStack,&wakeControl))
        Serial.println("owner_wake_smoke CREATE FAIL");
}
void loop(){delay(1000);}
