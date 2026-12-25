#include <Arduino.h>
#include "clone_visual_commit.hpp"
#include "clone_owner_mailbox.hpp"
#include "clone_owner_freertos_queue.hpp"
#include "clone_capture_freertos_queue.hpp"
#include "clone_capture_tag_freertos.hpp"
#include "clone_event_wake_freertos.hpp"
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
