#include <Arduino.h>
#include "clone_pose_use_freertos.hpp"
#include "clone_thermal_pose_snapshot.hpp"
using namespace ase;
using Slot=CloneThermalRetainedSlot<ThermalPoseSnapshot>;
using Tx=PoseUseTransaction<ThermalPoseSnapshot>;
static CloneCaptureTagSpinLock mux;
static PoseUseBootClock clockUs;
static OwnerLifetimeCounter<> counter;
using Api=PoseUseTargetSerialized<ThermalPoseSnapshot>;
// Synthetic pose only. No camera/IMU/actuator or second task.
// Real clock, so a deadline miss is measured rather than hidden by fake time.
static unsigned ready=0,accepted=0,rejectedAfterGap=0,unexpected=0;
static int64_t captureMax=0,commitMax=0,consumeMax=0;
static void updateMax(int64_t& maxValue,int64_t start){
    const int64_t delta=esp_timer_get_time()-start;
    if(delta>maxValue)maxValue=delta;
}
static void trial(unsigned i){
    const PoseExtrapolationBudget b={.1f,2.f,.1f,1e-6f,20000};
    // initialize() is one-shot; fresh trial storage, persistent boot counter.
    // No outstanding work, references, or mailbox copies survive this call.
    OwnerLifetimeHandle owner;
    PoseUsePolicy<> policy(counter);
    Slot slot;
    Tx::Mailbox box;
    Api api(mux,clockUs,slot,owner,policy,box);
    mux.lock();
    owner=counter.issue();
    const uint64_t t=uint64_t(esp_timer_get_time());
    const bool init=owner.valid()&&policy.replace(b)&&slot.initialize(i+1,1,t-1,true)&&slot.advance(t,PoseThermalProvenance::fresh);
    const auto ticket=slot.ticket();
    const ThermalPoseSnapshot s={ticket,{1,0,0,0},{2,1,0},t-10,t,20000,20000};
    const bool stored=init&&slot.publish(ticket,&s,t)==RetainedPublish::stored;
    mux.unlock();
    if(!stored){++unexpected;return;}
    Tx::Capture c;Tx::Prepared v;PoseUseCommit out{};
    int64_t start=esp_timer_get_time();
    const bool captured=api.capture(c);updateMax(captureMax,start);
    const uint64_t p=uint64_t(esp_timer_get_time());
    if(!captured||!Tx::prepare(c,p,p+1000,v))return;
    ++ready;
    start=esp_timer_get_time();const bool committed=api.commit(v);updateMax(commitMax,start);
    if(!committed)return;
    start=esp_timer_get_time();const bool consumed=api.consume(0,out);updateMax(consumeMax,start);
    if(consumed)++accepted;
    mux.lock();const bool gap=slot.gap();mux.unlock();
    out.useUs=42;
    if(gap&&!api.consume(0,out)&&out.useUs==42)++rejectedAfterGap;
    else ++unexpected;
}
void setup(){
    Serial.begin(115200);
    delay(1000);
    for(unsigned i=0;i<512;++i){
        trial(i);
        if(i%32==0)delay(1);
    }
    Serial.printf("pose-use-smoke ready=%u accepted=%u rejectedAfterGap=%u unexpected=%u adapterBytes=%u muxBytes=%u captureElapsedMaxUs=%lld commitElapsedMaxUs=%lld consumeElapsedMaxUs=%lld\n",
        ready,accepted,rejectedAfterGap,unexpected,unsigned(sizeof(Api)),unsigned(sizeof(mux)),
        (long long)captureMax,(long long)commitMax,(long long)consumeMax);
}
void loop(){delay(1000);}
