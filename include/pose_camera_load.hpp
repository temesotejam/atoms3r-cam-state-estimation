#pragma once
// Independent diagnostic only. No real IMU, visual fusion or image export.
// Include only for ASE_POSE_CAMERA_MODE=1 (capture) or 2 (pool + scan).
#include <Arduino.h>
#include <esp_camera.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <driver/i2c.h>
#include <atomic>
#include "camera_frame.hpp"
#include "pose_camera_slots.hpp"
#include "pose_latency_histogram.hpp"
#if ASE_POSE_CAMERA_MODE==2
#include "locked_camera_pool.hpp"
#include "image_probe.hpp"
#endif
namespace ase {
class PoseCameraLoad {
    static_assert(ASE_POSE_CAMERA_MODE==1||ASE_POSE_CAMERA_MODE==2,"camera mode");
    static constexpr size_t bytes=cameraBytes(false);
#if ASE_POSE_CAMERA_MODE==2
    struct PoolLock {
        portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
        void lock(){portENTER_CRITICAL(&mux);}
        void unlock(){portEXIT_CRITICAL(&mux);}
    };
    using Pool=LockedCameraPool<4,2,PoolLock>;
    Pool pool_;
    volatile uint32_t sink_=0; // Prevent elimination; never print image-derived data.
#endif
    std::atomic<bool> done_{false};
    uint64_t first_=0;
    PoseCameraSlots slots_;
    PoseLatencyHistogram wait_,work_;
    uint32_t missing_=0,invalid_=0,valid_=0,published_=0,scanned_=0,ontime_=0;
    uint32_t workFailed_=0;
    unsigned stackHwm_=0;
    bool created_=false;
    static uint64_t now(){return uint64_t(esp_timer_get_time());}
    static void entry(void* self){static_cast<PoseCameraLoad*>(self)->run();}
    void run(){
        while(now()<first_+PoseCameraSlots::count*PoseCameraSlots::period){
            const auto begin=now();
            uint32_t k=0;
            if(!slots_.claim(first_,begin,k)){vTaskDelay(1);continue;}
            camera_fb_t* fb=esp_camera_fb_get(); // May block past slot/window.
            const auto received=now();
            wait_.record(received-begin);
            bool success=false;
            if(!fb)++missing_;
            else{
                bool published=false;
                if(cameraFrameOK(fb->buf,fb->width,fb->height,fb->len,
                                 fb->format==PIXFORMAT_GRAYSCALE,false)){
                    ++valid_;
#if ASE_POSE_CAMERA_MODE==2
                    // Driver timestamp unused by this load-only diagnostic.
                    // Do not start extra image work after the slot expires.
                    if(PoseCameraSlots::onTime(first_,k,received)){
                        published=pool_.publishCopy(fb->buf,bytes,0,received);
                        if(published)++published_;
                    }
#else
                    success=true;
#endif
                }else ++invalid_;
                esp_camera_fb_return(fb); // Always return before shared read.
#if ASE_POSE_CAMERA_MODE==2
                if(published&&PoseCameraSlots::onTime(first_,k,now())){
                    bool scanned=false;
                    const bool leased=pool_.read(1,[&](const uint8_t* data,size_t n,const Pool::Frame&){
                        ImageProbeStats stats{};
                        scanned=imageProbeScan(data,n,stats);
                        if(scanned)sink_=stats.sum^stats.horizontal;
                    });
                    success=leased&&scanned;
                    if(success)++scanned_;
                }
#else
                (void)published;
#endif
            }
            const auto finish=now();
            work_.record(finish-begin);
            if(success&&PoseCameraSlots::onTime(first_,k,finish))++ontime_;
            if(!success)++workFailed_;
        }
        stackHwm_=unsigned(uxTaskGetStackHighWaterMark(nullptr));
        done_.store(true,std::memory_order_release); // final report write
        for(;;)vTaskSuspend(nullptr); // no deletion or driver teardown during probe
    }
public:
    bool init(){
        // Same board mapping and SCCB0 ownership as camera-y8-port0.
        pinMode(18,OUTPUT);digitalWrite(18,LOW);delay(500);
        i2c_config_t bus={};
        bus.mode=I2C_MODE_MASTER;bus.sda_io_num=GPIO_NUM_12;bus.scl_io_num=GPIO_NUM_9;
        bus.sda_pullup_en=GPIO_PULLUP_ENABLE;bus.scl_pullup_en=GPIO_PULLUP_ENABLE;
        bus.master.clk_speed=100000;
        auto err=i2c_param_config(I2C_NUM_0,&bus);
        if(err==ESP_OK)err=i2c_driver_install(I2C_NUM_0,bus.mode,0,0,0);
        if(err!=ESP_OK){Serial.printf("pose-camera bus-error=%d\n",int(err));return false;}
        camera_config_t c={};
        c.pin_pwdn=-1;c.pin_reset=-1;c.pin_xclk=21;
        c.pin_sccb_sda=-1;c.pin_sccb_scl=-1;c.sccb_i2c_port=0;
        c.pin_d0=3;c.pin_d1=42;c.pin_d2=46;c.pin_d3=48;
        c.pin_d4=4;c.pin_d5=17;c.pin_d6=11;c.pin_d7=13;
        c.pin_vsync=10;c.pin_href=14;c.pin_pclk=40;
        c.xclk_freq_hz=20000000;c.ledc_timer=LEDC_TIMER_0;c.ledc_channel=LEDC_CHANNEL_0;
        c.pixel_format=PIXFORMAT_GRAYSCALE;c.frame_size=FRAMESIZE_QQVGA;
        c.jpeg_quality=12;c.fb_count=1;c.fb_location=CAMERA_FB_IN_PSRAM;
        c.grab_mode=CAMERA_GRAB_WHEN_EMPTY;
        err=esp_camera_init(&c);
        if(err!=ESP_OK){Serial.printf("pose-camera init-error=%d\n",int(err));return false;}
        const sensor_t* sensor=esp_camera_sensor_get();
        if(!sensor||sensor->id.PID!=GC0308_PID){
            Serial.println("pose-camera unexpected sensor");return false;
        }
#if ASE_POSE_CAMERA_MODE==2
        auto* storage=static_cast<uint8_t*>(heap_caps_malloc(4*bytes,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        if(!storage||!pool_.bind(storage,bytes,4*bytes)){
            if(storage)heap_caps_free(storage);
            Serial.println("pose-camera pool allocation/bind failed");return false;
        }
#endif
        return true; // On failure abort measurement; reboot to retry.
    }
    bool start(uint64_t first){
        first_=first;
        // Set before task launch; no worker reads it.
        created_=xTaskCreatePinnedToCore(entry,"pose-camera",4096,this,1,nullptr,0)==pdPASS;
        if(!created_)done_.store(true,std::memory_order_release);
        return created_;
    }
    bool ready()const{return done_.load(std::memory_order_acquire);}
    void report()const{
        const bool counts=slots_.claimed+slots_.missed()==PoseCameraSlots::count&&
          slots_.claimed==missing_+invalid_+valid_&&wait_.count()==slots_.claimed&&
          work_.count()==slots_.claimed&&ontime_+workFailed_<=slots_.claimed&&
          scanned_<=published_&&published_<=valid_;
        Serial.printf("pose-camera mode=%d created=%d countsOk=%d slots=%u claimed=%u skip=%u valid=%u invalid=%u missing=%u published=%u scanned=%u ontime=%u failed=%u stackHwmBytes=%u objectBytes=%u\n",
          ASE_POSE_CAMERA_MODE,int(created_),int(counts),unsigned(PoseCameraSlots::count),
          unsigned(slots_.claimed),unsigned(slots_.missed()),unsigned(valid_),unsigned(invalid_),
          unsigned(missing_),unsigned(published_),unsigned(scanned_),unsigned(ontime_),
          unsigned(workFailed_),stackHwm_,unsigned(sizeof(*this)));
        for(unsigned metric=0;metric<2;++metric){
            const auto& h=metric?work_:wait_;
            Serial.printf("pose-camera hist=%s bins=",metric?"total-wall-us":"get-wall-us");
            for(unsigned j=0;j<16;++j)Serial.printf("%s%u",j?",":"",unsigned(h.bins[j]));
            Serial.println();
        }
        Serial.printf("pose-camera internalMin=%u psramMin=%u\n",
          unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)),
          unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)));
    }
};
}
