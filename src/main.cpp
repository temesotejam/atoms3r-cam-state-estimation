// Diagnostic only: host-read timestamps and masks are not sensor sample times.
#include <Arduino.h>
#include <M5Unified.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include "rest_window.hpp"

static ase::Tilt tilt;
static ase::AsyncTilt asyncTilt;
static ase::RestWindow rest;
enum class Mode { baseline, collecting, asynchronous, fault };
static Mode mode=Mode::baseline;
static constexpr float rad=0.017453292519943295f;
static uint64_t epoch=0, maxRead=0, maxFilter=0;
static uint32_t polls=0, gm=0, am=0, acceptedG=0, acceptedA=0, unpairedA=0;
static uint32_t starts=0, readyCount=0, faults=0;
static const char* modeName(){
  switch(mode){
    case Mode::baseline:return "baseline";
    case Mode::collecting:return "collecting";
    case Mode::asynchronous:return "async";
    default:return "fault";
  }
}
static void fail(){mode=Mode::fault;++faults;}
static void commands(){
  // Explicit operator assertion of physical rest; never automatically re-zero yaw.
  for(unsigned i=0;i<8&&Serial.available();++i){
    const int c=Serial.read();
    if(c=='b'){tilt.reset();mode=Mode::baseline;}
    else if(c=='c'){rest.start(esp_timer_get_time());mode=Mode::collecting;++starts;}
  }
}
void setup() {
  auto cfg=M5.config();
  M5.begin(cfg);
  Serial.begin(115200);
  M5.Imu.setCalibration(0,0,0);
  epoch=esp_timer_get_time();
  Serial.printf("diagnostic only; imu=%d; sizeofTilt=%u sizeofAsync=%u sizeofRest=%u; b=baseline c=calibrate while physically stationary\n",
    int(M5.Imu.getType()),unsigned(sizeof(tilt)),unsigned(sizeof(asyncTilt)),unsigned(sizeof(rest)));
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
    if(a&&ok)acceptedA+=tilt.accel(t,v);
    else if(a)++unpairedA;
  }else if(mode==Mode::collecting){
    ase::Quat q;ase::Vec3 bias;
    const auto s=rest.feed(t,g,w,a,v,q,bias);
    if(s==ase::RestWindow::Status::rejected)fail();
    else if(s==ase::RestWindow::Status::ready){
      if(asyncTilt.reset(q,bias)&&asyncTilt.gyro(t,w)){
        mode=Mode::asynchronous;++readyCount;++acceptedG;
      }else fail();
    }
  }else if(mode==Mode::asynchronous){
    if(g)acceptedG+=asyncTilt.gyro(t,w);
    if(a)acceptedA+=asyncTilt.accel(t,v);
    if(!asyncTilt.fresh(t))fail();
  }
  const uint64_t duration=esp_timer_get_time()-start;
  if(duration>maxFilter)maxFilter=duration;
  const uint64_t now=esp_timer_get_time();
  if(mode==Mode::asynchronous&&!asyncTilt.fresh(now))fail();
  if(now-epoch>=1000000) {
    const bool baseline=mode==Mode::baseline;
    const auto q=baseline?tilt.q():asyncTilt.q();
    const bool fresh=baseline?tilt.fresh(now):mode==Mode::asynchronous&&asyncTilt.fresh(now);
    Serial.printf("interval_us=%llu mode=%s polls=%u masks_g=%u masks_a=%u accepted_g=%u accepted_a=%u unpaired_a=%u starts=%u ready=%u faults=%u read_max_wall_us=%llu filter_max_wall_us=%llu fresh=%d q_candidate=%f,%f,%f,%f internal_free=%u psram_free=%u\n",
      (unsigned long long)(now-epoch),modeName(),unsigned(polls),unsigned(gm),unsigned(am),unsigned(acceptedG),unsigned(acceptedA),unsigned(unpairedA),
      unsigned(starts),unsigned(readyCount),unsigned(faults),(unsigned long long)maxRead,(unsigned long long)maxFilter,int(fresh),q.w,q.x,q.y,q.z,
      unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
    epoch=now; polls=gm=am=acceptedG=acceptedA=unpairedA=0; maxRead=maxFilter=0;
  }
  delay(1);
}
