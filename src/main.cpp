// Diagnostic only: host-read timestamps and masks are not sensor sample times.
#include <Arduino.h>
#include <M5Unified.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include "rest_window.hpp"
#include "diagnostic_clock.hpp"
#include "diagnostic_log.hpp"
#if defined(ASE_CPU_PROBE)
void aseStartCpuProbes();
#endif
#if defined(ASE_CONTROL_PROBE)
void aseStartControlProbe();
#endif
#if defined(ASE_COMBINED_DIAGNOSTIC)
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
bool aseStartCameraTask();
#endif

#if defined(ASE_POSE_HISTORY)
#include "esp_pose_history.hpp"
using HistoryWriter=ase::EspHistoryWriter;
static HistoryWriter poseWriter;
ase::EspHistoryWriter::History& asePoseHistory(){return poseWriter.history();}
#if defined(ASE_CAMERA_PAIR_DIAGNOSTIC)
uint64_t aseCameraPoseEpoch(){return poseWriter.history().epoch();}
bool aseCameraPosePair(uint64_t t0,uint64_t t1,uint64_t epoch){
  using History=HistoryWriter::History;
  History::Pair pair{};
  auto& h=poseWriter.history();
  if(!h.pair(t0,t1,epoch,pair))return false;
  ase::Quat q0{},q1{};
  if(!History::interpolate(pair.first,t0,q0)||!History::interpolate(pair.second,t1,q1))return false;
  // Diagnostic only; no correction or uncalibrated projection.
  return h.withCurrent(epoch,[]{});
}
#endif
static uint32_t historyStored=0,historyRejected=0,historyInvalidated=0;
#endif
static ase::Tilt tilt;
static ase::AsyncTilt asyncTilt;
static ase::RestWindow rest;
enum class Mode { baseline, collecting, asynchronous, fault };
static Mode mode=Mode::baseline;
static constexpr float rad=0.017453292519943295f;
static uint64_t epoch=0, maxRead=0, maxFilter=0;
static uint32_t polls=0, gm=0, am=0, acceptedG=0, acceptedA=0, unpairedA=0;
static uint32_t starts=0, readyCount=0, faults=0;
static ase::EventClock rawG,rawA,usedG,usedA;
static ase::PublishClock publication;
static ase::Quat published={1,0,0,0};
static bool publishedFresh=false;
static uint32_t freshPublications=0, modeChanges=0;
static uint64_t lastLogWall=0;
#if defined(ASE_CONTROL_PROBE_MANUAL)
// Owned only by Arduino setup/loop. One explicit trial per boot.
static bool manualProbeAllowed=false, manualProbeRequested=false;
#endif
static void resetModeMetrics(){
  usedG={};usedA={};publishedFresh=false;++modeChanges;
#if defined(ASE_POSE_HISTORY)
  poseWriter.invalidate();
#endif
}
static unsigned long long u64(uint64_t v){return static_cast<unsigned long long>(v);}
static long long age(const ase::EventClock& c,uint64_t now){return static_cast<long long>(c.age(now));}
static const char* modeName(){
  switch(mode){
    case Mode::baseline:return "baseline";
    case Mode::collecting:return "collecting";
    case Mode::asynchronous:return "async";
    default:return "fault";
  }
}
static void fail(){mode=Mode::fault;++faults;resetModeMetrics();}
static void commands(){
  // Explicit operator assertion of physical rest; never automatically re-zero yaw.
  for(unsigned i=0;i<8&&Serial.available();++i){
    const int c=Serial.read();
    if(c=='b'){tilt.reset();mode=Mode::baseline;resetModeMetrics();}
    else if(c=='c'){rest.start(esp_timer_get_time());mode=Mode::collecting;++starts;resetModeMetrics();}
#if defined(ASE_CONTROL_PROBE_MANUAL)
    else if(c=='p'){
      const uint64_t now=esp_timer_get_time();
      if(!manualProbeAllowed || manualProbeRequested || mode!=Mode::asynchronous || !M5.Imu.isEnabled() || !asyncTilt.fresh(now)){
        ASE_LOGF("ctrl_probe_request_rejected now_us=%llu mode=%s allowed=%d requested=%d\n",u64(now),modeName(),int(manualProbeAllowed),int(manualProbeRequested));
      }else{
        manualProbeRequested=true;
        ASE_LOGF("ctrl_probe_request now_us=%llu mode=async operator_confirmed=1\n",u64(now));
        aseStartControlProbe();
      }
    }
#endif
  }
}
void setup() {
  auto cfg=M5.config();
#if defined(ASE_COMBINED_DIAGNOSTIC)
  // Board probing can manipulate camera pins; finish it before camera starts.
  // The external I2C port aliases controller 0: no external devices in this build.
  cfg.external_imu=false;
  cfg.external_rtc=false;
#endif
  M5.begin(cfg);
  Serial.begin(115200);
#if defined(ASE_QUEUED_LOG)
  if(!aseStartLogTask())Serial.println("logger_init_failed; diagnostic TX disabled");
#endif
  M5.Imu.setCalibration(0,0,0);
  epoch=esp_timer_get_time();publication.start(epoch);
  ASE_LOGF("diagnostic only; imu=%d; sizeofTilt=%u sizeofAsync=%u sizeofRest=%u; b=baseline c=calibrate while physically stationary\n",
    int(M5.Imu.getType()),unsigned(sizeof(tilt)),unsigned(sizeof(asyncTilt)),unsigned(sizeof(rest)));
#if defined(ASE_COMBINED_DIAGNOSTIC)
  const int core=int(xPortGetCoreID());
  const bool launch=core==1 && M5.Imu.isEnabled() && aseStartCameraTask();
  ASE_LOGF("combined imu_core=%d camera_task_created=%d expected_camera_core=0; no external I2C; camera initialization asynchronous\n",
    core,int(launch));
#endif
#if defined(ASE_CPU_PROBE)
#if defined(ASE_COMBINED_DIAGNOSTIC)
  if(launch)aseStartCpuProbes();
#else
  if(M5.Imu.isEnabled())aseStartCpuProbes();
#endif
#endif
#if defined(ASE_CONTROL_PROBE_MANUAL)
#if defined(ASE_COMBINED_DIAGNOSTIC)
  manualProbeAllowed=launch;
#else
  manualProbeAllowed=M5.Imu.isEnabled();
#endif
  ASE_LOGLN("ctrl_probe_manual: c at physical rest; verify async and camera/patch logs if combined; then p once; reboot to repeat");
#elif defined(ASE_CONTROL_PROBE)
#if defined(ASE_COMBINED_DIAGNOSTIC)
  if(launch)aseStartControlProbe();
#else
  if(M5.Imu.isEnabled())aseStartControlProbe();
#endif
#endif
}
void loop() {
  commands();
  if(!M5.Imu.isEnabled()){if(mode==Mode::collecting||mode==Mode::asynchronous)fail();delay(1000);return;}
  const uint64_t t0=esp_timer_get_time();
  const auto mask=M5.Imu.update();
  const uint64_t t1=esp_timer_get_time();
  ++polls;
  if(t1-t0>maxRead)maxRead=t1-t0;
  const uint64_t t=t0+(t1-t0)/2;
  const bool g=mask&m5::IMU_Class::sensor_mask_gyro;
  const bool a=mask&m5::IMU_Class::sensor_mask_accel;
  gm+=g; am+=a;
  if(g)rawG.mark(t);
  if(a)rawA.mark(t);
  ase::Vec3 w={},v={};
  if(g||a){
    const auto d=M5.Imu.getImuData();
    if(g)w={d.gyro.x*rad,d.gyro.y*rad,d.gyro.z*rad};
    if(a)v={d.accel.x,d.accel.y,d.accel.z};
  }
  const uint64_t start=esp_timer_get_time();
  if(mode==Mode::baseline){
    const bool ok=g&&tilt.gyro(t,w);
    acceptedG+=ok;
    if(ok)usedG.mark(t);
    if(a&&ok){if(tilt.accel(t,v)){++acceptedA;usedA.mark(t);}}
    else if(a)++unpairedA;
  }else if(mode==Mode::collecting){
    ase::Quat q;ase::Vec3 bias;
    const auto s=rest.feed(t,g,w,a,v,q,bias);
    if(s==ase::RestWindow::Status::rejected)fail();
    else if(s==ase::RestWindow::Status::ready){
      if(asyncTilt.reset(q,bias)&&asyncTilt.gyro(t,w)){
        mode=Mode::asynchronous;resetModeMetrics();++readyCount;++acceptedG;usedG.mark(t);
      }else fail();
    }
  }else if(mode==Mode::asynchronous){
    if(g&&asyncTilt.gyro(t,w)){++acceptedG;usedG.mark(t);}
    if(a&&asyncTilt.accel(t,v)){++acceptedA;usedA.mark(t);}
    if(!asyncTilt.fresh(t))fail();
  }
  const uint64_t duration=esp_timer_get_time()-start;
  if(duration>maxFilter)maxFilter=duration;
  const uint64_t now=esp_timer_get_time();
  if(mode==Mode::asynchronous&&!asyncTilt.fresh(now))fail();
#if defined(ASE_POSE_HISTORY)
  // One call per poll, after BOTH events and the wall-time freshness check.
  // This is a diagnostic history producer only; no camera correction applied.
  if(mode==Mode::asynchronous){
    const auto result=poseWriter.sample(asyncTilt,now);
    historyStored+=result==HistoryWriter::Result::stored;
    historyRejected+=result==HistoryWriter::Result::rejected;
    historyInvalidated+=result==HistoryWriter::Result::invalidated;
  }
#endif
  if(publication.due(now)){
    const bool baseline=mode==Mode::baseline;
    published=baseline?tilt.q():asyncTilt.q();
    publishedFresh=baseline?tilt.fresh(now):mode==Mode::asynchronous&&asyncTilt.fresh(now);
    freshPublications+=publishedFresh;
  }
  if(now-epoch>=1000000) {
    const auto q=published;
    const bool fresh=publishedFresh;
    ASE_LOGF("window_start_us=%llu window_end_us=%llu interval_us=%llu mode=%s polls=%u masks_g=%u masks_a=%u accepted_g=%u accepted_a=%u unpaired_a=%u starts=%u ready=%u faults=%u read_max_wall_us=%llu filter_max_wall_us=%llu fresh=%d q_candidate=%f,%f,%f,%f internal_free=%u psram_free=%u\n",
      u64(epoch),u64(now),u64(now-epoch),modeName(),unsigned(polls),unsigned(gm),unsigned(am),unsigned(acceptedG),unsigned(acceptedA),unsigned(unpairedA),
      unsigned(starts),unsigned(readyCount),unsigned(faults),(unsigned long long)maxRead,(unsigned long long)maxFilter,int(fresh),q.w,q.x,q.y,q.z,
      unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    ASE_LOGF("timing window_start_us=%llu window_end_us=%llu raw_g_age=%lld raw_a_age=%lld used_g_age=%lld used_a_age=%lld raw_g_gap_max=%llu raw_a_gap_max=%llu used_g_gap_max=%llu used_a_gap_max=%llu pub=%u pub_fresh=%u pub_skipped=%llu pub_gap_max=%llu pub_late_max=%llu pub_age=%lld mode_changes=%u prev_log_wall_us=%llu\n",
      u64(epoch),u64(now),age(rawG,now),age(rawA,now),age(usedG,now),age(usedA,now),
      u64(rawG.maxGap),u64(rawA.maxGap),u64(usedG.maxGap),u64(usedA.maxGap),
      unsigned(publication.events.count),unsigned(freshPublications),u64(publication.skipped),
      u64(publication.events.maxGap),u64(publication.maxLate),age(publication.events,now),
      unsigned(modeChanges),u64(lastLogWall));
#if defined(ASE_COMBINED_DIAGNOSTIC)
    ASE_LOGF("imu_task core=%d stack_hwm_bytes=%u\n",int(xPortGetCoreID()),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
#endif
#if defined(ASE_POSE_HISTORY)
    ASE_LOGF("history epoch=%llu stored=%u rejected=%u invalidated=%u writer_bytes=%u\n",
      u64(poseWriter.history().epoch()),unsigned(historyStored),unsigned(historyRejected),
      unsigned(historyInvalidated),unsigned(sizeof(poseWriter)));
    historyStored=historyRejected=historyInvalidated=0;
#endif
    lastLogWall=esp_timer_get_time()-now;
    rawG.clearWindow();rawA.clearWindow();usedG.clearWindow();usedA.clearWindow();
    publication.clearWindow();freshPublications=modeChanges=0;
    epoch=now; polls=gm=am=acceptedG=acceptedA=unpairedA=0; maxRead=maxFilter=0;
  }
  delay(1);
}
