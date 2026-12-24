// Camera-only diagnostic. Driver timestamps are NOT exposure midpoints.
#include <Arduino.h>
#include "diagnostic_log.hpp"
#include <esp_camera.h>
#include <esp_timer.h>
#include <esp_heap_caps.h>
#include <cstring>
#include <driver/i2c.h>
#if defined(ASE_PATCH_TASK_DIAGNOSTIC)
#if !defined(ASE_POSE_HISTORY) || !defined(ASE_COMBINED_DIAGNOSTIC)
#error "Patch diagnostic requires combined pose history"
#endif
#include "shared_patch_consumer.hpp"
#include "esp_pose_history.hpp"
#if defined(ASE_ROTATION_MAP_DIAGNOSTIC)
#include "patch_rotation_map.hpp"
#if defined(ASE_VISUAL_QR_DIAGNOSTIC)
#include "timed_visual_candidate.hpp"
#endif
#if defined(ASE_ROBUST_ROTATION_MAP_DIAGNOSTIC)
#include "rotation_robust_map.hpp"
#endif
#endif
#endif

#ifndef ASE_CAMERA_EXTERNAL_SCCB
#define ASE_CAMERA_EXTERNAL_SCCB 0
#endif
#include "camera_frame.hpp"
#if defined(ASE_CAMERA_PAIR_DIAGNOSTIC)
#include "camera_pair_gate.hpp"
uint64_t aseCameraPoseEpoch();
bool aseCameraPosePair(uint64_t t0,uint64_t t1,uint64_t epoch);
#endif
#ifndef ASE_CAMERA_SHARED_POOL
#define ASE_CAMERA_SHARED_POOL 0
#endif
#if ASE_CAMERA_SHARED_POOL
#include "locked_camera_pool.hpp"
#if defined(ASE_IMAGE_PROBE)
#include "image_probe.hpp"
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

#ifndef ASE_CAMERA_YUV
#error "Select camera-y8 or camera-yuv"
#endif
namespace {
constexpr bool yuv=ASE_CAMERA_YUV!=0;
constexpr pixformat_t format=yuv?PIXFORMAT_YUV422:PIXFORMAT_GRAYSCALE;
constexpr size_t capacity=ase::cameraBytes(yuv);
uint8_t* snapshot=nullptr;
#if ASE_CAMERA_SHARED_POOL
struct PoolLock {
    portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
    void lock(){portENTER_CRITICAL(&mux);}
    void unlock(){portEXIT_CRITICAL(&mux);}
};
using SharedPool=ase::LockedCameraPool<4,2,PoolLock>;
SharedPool sharedPool;
uint32_t sharedPublished=0,sharedFailed=0,sharedReads=0;
#if defined(ASE_CAMERA_PAIR_DIAGNOSTIC)
ase::CameraPairGate pairGate;
uint32_t pairReasons[8]={},pairReady=0,pairUnavailable=0;
uint64_t pairMax=0;
void probePair(const SharedPool::Frame& f,uint64_t now){
    using Gate=ase::CameraPairGate;
    Gate::Pair p{};
    const auto r=pairGate.observe(f.sequence,f.driver_us,f.received_us,now,aseCameraPoseEpoch(),p);
    ++pairReasons[static_cast<unsigned>(r)];
    if(r==Gate::Result::candidate){
        if(aseCameraPosePair(p.t0,p.t1,p.epoch))++pairReady;else ++pairUnavailable;
    }
}
#endif
constexpr size_t snapshotCapacity=4*capacity;
#else
constexpr size_t snapshotCapacity=capacity;
#endif
bool ready=false;
#if ASE_CAMERA_EXTERNAL_SCCB
// App owns I2C0; the camera borrows it via pin_sccb_sda=-1.
// No Wire/Ex_I2C access on this controller during the diagnostic.
bool sccbOwned=false;
bool setupSccb0(){
    i2c_config_t cfg={};
    cfg.mode=I2C_MODE_MASTER;
    cfg.sda_io_num=GPIO_NUM_12;cfg.scl_io_num=GPIO_NUM_9;
    cfg.sda_pullup_en=GPIO_PULLUP_ENABLE;cfg.scl_pullup_en=GPIO_PULLUP_ENABLE;
    cfg.master.clk_speed=100000;
    esp_err_t err=i2c_param_config(I2C_NUM_0,&cfg);
    if(err==ESP_OK)err=i2c_driver_install(I2C_NUM_0,cfg.mode,0,0,0);
    if(err!=ESP_OK){ASE_LOGF("sccb0_init_error=0x%x\n",unsigned(err));return false;}
    sccbOwned=true;return true;
}
#endif
void stopAfterCameraInit(){
    const esp_err_t err=esp_camera_deinit();
    if(err!=ESP_OK){ASE_LOGF("camera_deinit_error=0x%x\n",unsigned(err));return;}
#if ASE_CAMERA_EXTERNAL_SCCB
    if(sccbOwned){
        const esp_err_t busErr=i2c_driver_delete(I2C_NUM_0);
        if(busErr==ESP_OK)sccbOwned=false;
        else ASE_LOGF("sccb0_delete_error=0x%x\n",unsigned(busErr));
    }
#endif
}
uint64_t epoch=0, waitMax=0, copyMax=0, holdMax=0, gapMax=0, lastReceive=0, lastStamp=0;
uint64_t ageMax=0;
#if defined(ASE_COMBINED_DIAGNOSTIC)
uint64_t prevCameraLogWall=0;
#endif
uint32_t ok=0, invalid=0, missing=0, badStamp=0;
size_t lastW=0,lastH=0,lastLen=0;
int lastFormat=-1;
volatile uint8_t sample=0;
uint64_t nowUs(){return static_cast<uint64_t>(esp_timer_get_time());}
void maxTo(uint64_t& m,uint64_t v){if(v>m)m=v;}
unsigned long long ull(uint64_t v){return static_cast<unsigned long long>(v);}
#if defined(ASE_PATCH_TASK_DIAGNOSTIC)
// Single task owns the bank and all these counters. Calibration and points
// are provisional test inputs, NOT physical measurements; never fuse results.
static_assert(ASE_CAMERA_SHARED_POOL && !yuv,"patch task requires packed Y8 pool");
ase::SharedPatchConsumer patchConsumer;
void patchTask(void*){
    using Consumer=ase::SharedPatchConsumer;
#if defined(ASE_GRID_PATCH_DIAGNOSTIC)
    uint32_t selectedFrames=0,emptySelections=0,selectedPoints=0,trackedPoints=0;
    uint16_t lastSelected=0,lastTracked=0;
    uint64_t maxSelection=0,selectionSum=0;
#else
    Consumer::Point points[16];
    for(int i=0;i<16;++i)points[i]={16+(i%4)*34,12+(i/4)*24};
#endif
    const Consumer::Calibration cal={{1,0,0,0},145,145,79.5f,59.5f};
    const TickType_t period=pdMS_TO_TICKS(100)>0?pdMS_TO_TICKS(100):1;
    uint32_t status[5]={}, observations=0, matches=0, candidates=0, retries=0;
    uint32_t sadBatches=0,sadTotal=0,sadRetriesTotal=0;
    uint64_t window=nowUs(), maxPoll=0, lastStart=0, maxGap=0, wallSum=0;
#if defined(ASE_ROTATION_MAP_DIAGNOSTIC)
    uint32_t mapStatus[5]={},mapExpired=0;
    uint64_t mapMax=0,mapSum=0;
    ase::RotationMapObservation lastMap{};
    bool haveMap=false;
#if defined(ASE_VISUAL_QR_DIAGNOSTIC)
    ase::VisualQrScratch qrWork{};
    ase::TimedVisualCandidate lastQr{};
    uint32_t qrStatus[5]={},qrRank[4]={},qrExpired=0;
    uint64_t qrSum=0,qrMax=0;
    // Attempt statistics, before freshness gate: [partial rank 0..2, full rank 3].
    uint32_t qrTailN[2]={},qrTailDof[2]={};
    float qrTailSum[2]={};
    bool haveQr=false;
#endif
#if defined(ASE_ROBUST_ROTATION_MAP_DIAGNOSTIC)
    uint32_t robustCalls=0,fitSum=0,fitMax=0;
    unsigned lastMask=0,lastFit=0,lastStatus=0,lastInputCount=0;
    uint64_t lastAttemptStamp=0,lastAttemptEpoch=0;
#endif
#endif
    for(;;){
        const TickType_t tick=xTaskGetTickCount();
        const uint64_t start=nowUs();
        if(lastStart)maxTo(maxGap,start-lastStart);
        lastStart=start;
        #if defined(ASE_ROTATION_MAP_DIAGNOSTIC)
        Consumer::Observation copied{};
        #endif
        Consumer::WorkDiagnostics work{};
        auto sink=[&](const Consumer::Observation& o){
            // Runs under history lock; only task-local scalar accounting.
            ++observations;matches+=o.count;candidates+=o.candidates;retries+=o.retries;
#if defined(ASE_ROTATION_MAP_DIAGNOSTIC)
            copied=o; // bounded value copy only; no solver under lock
#endif
        };
#if defined(ASE_GRID_PATCH_DIAGNOSTIC)
        Consumer::GridDiagnostics diag{};
#if defined(ASE_OWNER_TIMING_DIAGNOSTIC)
        Consumer::Timing timing{};
        uint64_t qrFinished=0;
        const auto s=patchConsumer.pollGrid(sharedPool,0,asePoseHistory(),nowUs,cal,diag,sink,&work,&timing);
#else
        const auto s=patchConsumer.pollGrid(sharedPool,0,asePoseHistory(),nowUs,cal,diag,sink,&work);
#endif
        if(diag.attempted){
            ++selectedFrames;
            if(!diag.selectedMask)++emptySelections;
            lastSelected=diag.selectedMask;lastTracked=diag.trackedMask;
            selectedPoints+=unsigned(__builtin_popcount(unsigned(lastSelected)));
            trackedPoints+=unsigned(__builtin_popcount(unsigned(lastTracked)));
            maxTo(maxSelection,diag.selectionUs);selectionSum+=diag.selectionUs;
        }
#else
        const auto s=patchConsumer.poll(sharedPool,0,asePoseHistory(),nowUs,cal,points,sink,&work);
#endif
        ++status[static_cast<unsigned>(s)];
        if(work.ran){++sadBatches;sadTotal+=work.candidates;sadRetriesTotal+=work.retries;}
#if defined(ASE_ROTATION_MAP_DIAGNOSTIC)
        if(s==Consumer::Status::candidate){
#if defined(ASE_VISUAL_QR_DIAGNOSTIC)
            const uint64_t qStart=nowUs();
            const auto q=ase::visualCandidate(ase::patchMapInput(copied,cal),qrWork);
            const uint64_t qDone=nowUs();
#if defined(ASE_OWNER_TIMING_DIAGNOSTIC)
            qrFinished=qDone;
#endif
            qrSum+=qDone-qStart;maxTo(qrMax,qDone-qStart);
            ++qrStatus[static_cast<unsigned>(q.status)];
            if((q.status==ase::VisualCandidateStatus::candidate ||
                q.status==ase::VisualCandidateStatus::noRotation) && q.qr.tailDof>0){
                const unsigned group=q.qr.rank==3?1u:0u;
                ++qrTailN[group];qrTailDof[group]+=q.qr.tailDof;
                qrTailSum[group]+=q.qr.tailSsq;
            }
            if(q.status==ase::VisualCandidateStatus::candidate){
                ++qrRank[q.qr.rank];
                bool accepted=false;
                asePoseHistory().withCurrent(q.epoch,[&]{
                    if(q.fresh(qDone,q.epoch,50000)){lastQr=q;haveQr=true;accepted=true;}
                });
                if(!accepted)++qrExpired;
            }
#endif
            const uint64_t t=nowUs();
#if defined(ASE_ROBUST_ROTATION_MAP_DIAGNOSTIC)
            const auto robust=ase::estimateRobustRotationMap(ase::patchMapInput(copied,cal));
            const uint64_t done=nowUs();
            const auto& result=robust.observation;
            ++robustCalls;fitSum+=robust.fitAttempts;
            if(robust.fitAttempts>fitMax)fitMax=robust.fitAttempts;
            lastMask=robust.selectedMask;lastFit=robust.fitAttempts;
            lastStatus=static_cast<unsigned>(result.status);lastInputCount=copied.count;
            lastAttemptStamp=result.stamp;lastAttemptEpoch=result.epoch;
#else
            const auto result=ase::estimateRotationMap(ase::patchMapInput(copied,cal));
            const uint64_t done=nowUs();
#endif
            maxTo(mapMax,done-t);mapSum+=done-t;
            ++mapStatus[static_cast<unsigned>(result.status)];
            if(result.status==ase::RotationMapStatus::candidate){
                bool accepted=false;
                asePoseHistory().withCurrent(result.epoch,[&]{
                    if(result.fresh(done,result.epoch,50000)){
                        lastMap=result;haveMap=true;accepted=true;
                    }
                });
                if(!accepted)++mapExpired;
            }
        }
#endif
        const uint64_t end=nowUs();
        maxTo(maxPoll,end-start);wallSum+=end-start;
#if defined(ASE_OWNER_TIMING_DIAGNOSTIC)
        // No logging under a lease or history lock. Per-poll, not every captured frame.
        if(timing.seq)ASE_LOGF("owner_timing seq=%llu stamp_us=%llu received_us=%llu entry_us=%llu released_us=%llu bracket_at_us=%llu qr_done_us=%llu poll_end_us=%llu plan=%u bracket=%u status=%u calibrated=0 fusion=0\n",
            ull(timing.seq),ull(timing.stamp),ull(timing.received),ull(timing.entry),ull(timing.released),ull(timing.bracketAt),ull(qrFinished),ull(end),unsigned(timing.plan),unsigned(timing.bracket),unsigned(s));
#endif
        if(end-window>=1000000){
            ASE_LOGF("patch_diag window_start_us=%llu window_end_us=%llu interval_us=%llu empty=%u reject=%u seed=%u no_obs=%u candidate=%u obs=%u matches=%u sad_candidates=%u retries=%u sad_batches=%u sad_candidates_total=%u sad_retries_total=%u poll_max_us=%llu poll_wall_sum_us=%llu gap_max_us=%llu stack_hwm_bytes=%u core=%d calibrated=0\n",
                ull(window),ull(end),ull(end-window),unsigned(status[0]),unsigned(status[1]),unsigned(status[2]),unsigned(status[3]),unsigned(status[4]),
                unsigned(observations),unsigned(matches),unsigned(candidates),unsigned(retries),
                 unsigned(sadBatches),unsigned(sadTotal),unsigned(sadRetriesTotal),
                ull(maxPoll),ull(wallSum),ull(maxGap),unsigned(uxTaskGetStackHighWaterMark(nullptr)),int(xPortGetCoreID()));
#if defined(ASE_GRID_PATCH_DIAGNOSTIC)
            ASE_LOGF("grid_diag window_start_us=%llu window_end_us=%llu interval_us=%llu attempts=%u empty=%u selected_points=%u tracked_points=%u last_selected=%04x last_tracked=%04x select_max_us=%llu select_wall_sum_us=%llu\n",
                ull(window),ull(end),ull(end-window),unsigned(selectedFrames),unsigned(emptySelections),unsigned(selectedPoints),unsigned(trackedPoints),
                unsigned(lastSelected),unsigned(lastTracked),ull(maxSelection),ull(selectionSum));
            selectedFrames=emptySelections=selectedPoints=trackedPoints=0;
            lastSelected=lastTracked=0;maxSelection=selectionSum=0;
#endif
            #if defined(ASE_ROTATION_MAP_DIAGNOSTIC)
            ASE_LOGF("map_diag window_start_us=%llu window_end_us=%llu interval_us=%llu invalid=%u spread=%u singular=%u gate=%u candidate=%u expired=%u solve_wall_max_us=%llu solve_wall_sum_us=%llu calibrated=0 fusion=0\n",
                ull(window),ull(end),ull(end-window),unsigned(mapStatus[0]),unsigned(mapStatus[1]),unsigned(mapStatus[2]),unsigned(mapStatus[3]),unsigned(mapStatus[4]),unsigned(mapExpired),ull(mapMax),ull(mapSum));
            // Historical sample, not a live published orientation; timestamp retained.
            if(haveMap)ASE_LOGF("map_sample ref_us=%llu stamp_us=%llu epoch=%llu n=%u delta_rad=%.8g,%.8g,%.8g cov_rad2=%.8g,%.8g,%.8g,%.8g,%.8g,%.8g cost=%.8g historical=1\n",
                ull(lastMap.refStamp),ull(lastMap.stamp),ull(lastMap.epoch),unsigned(lastMap.count),
                double(lastMap.delta[0]),double(lastMap.delta[1]),double(lastMap.delta[2]),
                double(lastMap.cov[0][0]),double(lastMap.cov[0][1]),double(lastMap.cov[0][2]),double(lastMap.cov[1][1]),double(lastMap.cov[1][2]),double(lastMap.cov[2][2]),double(lastMap.cost));
#if defined(ASE_ROBUST_ROTATION_MAP_DIAGNOSTIC)
            // Mask uses the compact MAP input order, NOT the grid cell mask.
            // Last attempt may be rejected or expired; not tied to map_sample.
            ASE_LOGF("robust_diag window_start_us=%llu window_end_us=%llu interval_us=%llu calls=%u fit_sum=%u fit_max=%u last_stamp_us=%llu last_epoch=%llu last_input_n=%u last_mask=%04x last_fit=%u last_solver_status=%u historical=1\n",
                ull(window),ull(end),ull(end-window),unsigned(robustCalls),unsigned(fitSum),unsigned(fitMax),
                ull(lastAttemptStamp),ull(lastAttemptEpoch),lastInputCount,lastMask,lastFit,lastStatus);
            robustCalls=fitSum=fitMax=0;
            lastMask=lastFit=lastStatus=lastInputCount=0;
            lastAttemptStamp=lastAttemptEpoch=0;
#endif
#if defined(ASE_VISUAL_QR_DIAGNOSTIC)
            ASE_LOGF("visual_qr_diag window_start_us=%llu window_end_us=%llu invalid=%u spread=%u translation_degenerate=%u no_rotation=%u candidate=%u rank1=%u rank2=%u rank3=%u expired=%u solve_wall_sum_us=%llu solve_wall_max_us=%llu tail_partial_n=%u tail_partial_df=%u tail_partial_ssq=%.8g tail_full_n=%u tail_full_df=%u tail_full_ssq=%.8g calibrated=0 fusion=0\n",
                ull(window),ull(end),unsigned(qrStatus[0]),unsigned(qrStatus[1]),unsigned(qrStatus[2]),unsigned(qrStatus[3]),unsigned(qrStatus[4]),unsigned(qrRank[1]),unsigned(qrRank[2]),unsigned(qrRank[3]),unsigned(qrExpired),ull(qrSum),ull(qrMax),
                unsigned(qrTailN[0]),unsigned(qrTailDof[0]),double(qrTailSum[0]),
                unsigned(qrTailN[1]),unsigned(qrTailDof[1]),double(qrTailSum[1]));
            if(haveQr){
                const auto& r=lastQr.qr.row;
                ASE_LOGF("visual_qr_sample ref_us=%llu stamp_us=%llu epoch=%llu n=%u rank=%u rotations=%u rows=%.8g,%.8g,%.8g,%.8g;%.8g,%.8g,%.8g,%.8g;%.8g,%.8g,%.8g,%.8g tail_ssq=%.8g tail_df=%u historical=1\n",
                    ull(lastQr.refStamp),ull(lastQr.stamp),ull(lastQr.epoch),lastQr.count,lastQr.qr.rank,lastQr.qr.rotations,
                    double(r[0][0]),double(r[0][1]),double(r[0][2]),double(r[0][3]),
                    double(r[1][0]),double(r[1][1]),double(r[1][2]),double(r[1][3]),
                    double(r[2][0]),double(r[2][1]),double(r[2][2]),double(r[2][3]),
                    double(lastQr.qr.tailSsq),unsigned(lastQr.qr.tailDof));
            }
            for(auto& n:qrStatus)n=0;
            for(auto& n:qrRank)n=0;
            qrExpired=0;qrSum=qrMax=0;haveQr=false;
            for(unsigned i=0;i<2;++i){qrTailN[i]=qrTailDof[i]=0;qrTailSum[i]=0;}
#endif
            for(auto& n:mapStatus)n=0;
            mapExpired=0;mapMax=mapSum=0;haveMap=false;
            #endif
            for(auto& n:status)n=0;
            observations=matches=candidates=retries=0;
            sadBatches=sadTotal=sadRetriesTotal=0;
            maxPoll=maxGap=wallSum=0;window=end;
        }
        // Approximate 10Hz, no catch-up burst after an overrun. Tick rounding
        // and scheduling can change actual cadence; record it above.
        const TickType_t elapsed=xTaskGetTickCount()-tick;
        vTaskDelay(elapsed<period?period-elapsed:1);
    }
}
#endif
#if defined(ASE_IMAGE_PROBE)
static_assert(ASE_CAMERA_SHARED_POOL && !yuv,"image probe requires packed Y8 pool");
#if !defined(ASE_PATCH_TASK_DIAGNOSTIC)
#error "Image probe comparison requires independent client 0"
#endif
// Client 1 exclusively owned by this task; no pointer escapes the lease.
// Bounded scan, no waiting or logging in callback; wall time includes preemption.
void imageProbeTask(void*){
    constexpr uint64_t deadline=100000;
    const TickType_t period=pdMS_TO_TICKS(100)>0?pdMS_TO_TICKS(100):1;
    uint64_t lastSeq=0,window=nowUs(),readMax=0,readSum=0,scanMax=0,scanSum=0;
    uint64_t ageMax=0,lastStart=0,gapMax=0;
    uint32_t polls=0,empty=0,duplicate=0,stale=0,bad=0,scans=0,onTime=0;
    ase::ImageProbeStats last{};
    for(;;){
        const TickType_t tick=xTaskGetTickCount();
        const uint64_t start=nowUs();
        if(lastStart)maxTo(gapMax,start-lastStart);
        lastStart=start;++polls;
        uint64_t received=0;
        bool scanned=false;
        const bool leased=sharedPool.read(1,[&](const uint8_t* data,size_t bytes,const SharedPool::Frame& f){
            const uint64_t begin=nowUs();
            const auto decision=ase::imageProbeDecision(f.sequence,lastSeq,f.received_us,begin,deadline);
            if(decision==ase::ImageProbeDecision::duplicate){++duplicate;return;}
            if(decision==ase::ImageProbeDecision::stale){++stale;return;}
            lastSeq=f.sequence;received=f.received_us;
            scanned=ase::imageProbeScan(data,bytes,last);
            const uint64_t wall=nowUs()-begin;
            if(scanned){++scans;scanSum+=wall;maxTo(scanMax,wall);}
            else ++bad;
        });
        const uint64_t done=nowUs();
        if(!leased)++empty;
        else {readSum+=done-start;maxTo(readMax,done-start);}
        if(scanned){
            maxTo(ageMax,done-received);
            if(ase::imageProbeOnTime(received,done,deadline))++onTime;
        }
        if(done-window>=1000000){
            ASE_LOGF("image_probe window_start_us=%llu window_end_us=%llu polls=%u empty=%u duplicate=%u stale=%u bad=%u scans=%u on_time=%u read_wall_sum_us=%llu read_wall_max_us=%llu scan_wall_sum_us=%llu scan_wall_max_us=%llu receive_age_max_us=%llu gap_max_us=%llu last_sum=%u last_horizontal=%u stack_hwm_bytes=%u core=%d\n",
                ull(window),ull(done),unsigned(polls),unsigned(empty),unsigned(duplicate),unsigned(stale),unsigned(bad),unsigned(scans),unsigned(onTime),
                ull(readSum),ull(readMax),ull(scanSum),ull(scanMax),ull(ageMax),ull(gapMax),
                unsigned(last.sum),unsigned(last.horizontal),unsigned(uxTaskGetStackHighWaterMark(nullptr)),int(xPortGetCoreID()));
            polls=empty=duplicate=stale=bad=scans=onTime=0;
            readMax=readSum=scanMax=scanSum=ageMax=gapMax=0;last={};window=done;
        }
        const TickType_t elapsed=xTaskGetTickCount()-tick;
        vTaskDelay(elapsed<period?period-elapsed:1);
    }
}
#endif
void memory(const char* phase){
    constexpr uint32_t internal=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    constexpr uint32_t external=MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT;
    ASE_LOGF("memory phase=%s internal_free=%u internal_min=%u internal_largest=%u psram_free=%u psram_min=%u psram_largest=%u\n",
        phase,unsigned(heap_caps_get_free_size(internal)),unsigned(heap_caps_get_minimum_free_size(internal)),
        unsigned(heap_caps_get_largest_free_block(internal)),unsigned(heap_caps_get_free_size(external)),
        unsigned(heap_caps_get_minimum_free_size(external)),unsigned(heap_caps_get_largest_free_block(external)));
}
}
#if defined(ASE_COMBINED_DIAGNOSTIC)
#if !ASE_CAMERA_SHARED_POOL || !ASE_CAMERA_EXTERNAL_SCCB
#error "Combined diagnostic requires shared pool and borrowed SCCB0"
#endif
static void cameraSetup(){
#else
void setup(){
    Serial.begin(115200);
#endif
    delay(500);
    memory("before");
    // M5Stack AtomS3R-CAM power gate and DVP mapping, not the M12.
    pinMode(18,OUTPUT);digitalWrite(18,LOW);delay(500);
    camera_config_t c={};
    c.pin_pwdn=-1;c.pin_reset=-1;c.pin_xclk=21;
#if ASE_CAMERA_EXTERNAL_SCCB
    if(!setupSccb0())return;
    c.pin_sccb_sda=-1;c.pin_sccb_scl=-1;
    ASE_LOGLN("sccb_mode=app_owned_port0");
#else
    c.pin_sccb_sda=12;c.pin_sccb_scl=9;
    ASE_LOGLN("sccb_mode=driver_default_port");
#endif
    c.pin_d0=3;c.pin_d1=42;c.pin_d2=46;c.pin_d3=48;
    c.pin_d4=4;c.pin_d5=17;c.pin_d6=11;c.pin_d7=13;
    c.pin_vsync=10;c.pin_href=14;c.pin_pclk=40;
    c.xclk_freq_hz=20000000;c.ledc_timer=LEDC_TIMER_0;c.ledc_channel=LEDC_CHANNEL_0;
    c.pixel_format=format;c.frame_size=FRAMESIZE_QQVGA;
    c.jpeg_quality=12;c.fb_count=1;c.fb_location=CAMERA_FB_IN_PSRAM;
    c.grab_mode=CAMERA_GRAB_WHEN_EMPTY;c.sccb_i2c_port=0;
    const esp_err_t err=esp_camera_init(&c);
    // On init failure stop until reboot; do not assume partial driver teardown succeeded.
    if(err!=ESP_OK){ASE_LOGF("camera_init_error=0x%x\n",unsigned(err));return;}
    const sensor_t* sensor=esp_camera_sensor_get();
    if(!sensor || sensor->id.PID!=GC0308_PID){
        ASE_LOGF("unexpected_sensor_pid=0x%x\n",sensor?unsigned(sensor->id.PID):0u);
        stopAfterCameraInit();return;
    }
    memory("driver");
    snapshot=static_cast<uint8_t*>(heap_caps_malloc(snapshotCapacity,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!snapshot){ASE_LOGLN("snapshot_alloc_failed");stopAfterCameraInit();return;}
#if ASE_CAMERA_SHARED_POOL
    if(!sharedPool.bind(snapshot,capacity,snapshotCapacity)){
        heap_caps_free(snapshot);snapshot=nullptr;stopAfterCameraInit();return;
    }
#if defined(ASE_PATCH_TASK_DIAGNOSTIC)
    // Bind completed before task creation. Pool lifetime is until reboot.
    const bool patchCreated=xTaskCreatePinnedToCore(patchTask,"ase_patch",8192,nullptr,1,nullptr,0)==pdPASS;
    ASE_LOGF("shared_pool slots=4 clients=2 bytes=%u metadata=%u sequential_consumers=0 patch_created=%d patch_bank_bytes=%u stack_reserved=8192\n",
        unsigned(snapshotCapacity),unsigned(sizeof(sharedPool)),int(patchCreated),unsigned(sizeof(patchConsumer)));
#if defined(ASE_IMAGE_PROBE)
    const bool imageCreated=xTaskCreatePinnedToCore(imageProbeTask,"ase_imgprobe",4096,nullptr,1,nullptr,0)==pdPASS;
    ASE_LOGF("image_probe_created=%d stack_reserved=4096 period_ms=100 receive_deadline_us=100000\n",int(imageCreated));
#endif
#else
    ASE_LOGF("shared_pool slots=4 clients=2 bytes=%u metadata=%u sequential_consumers=1\n",
        unsigned(snapshotCapacity),unsigned(sizeof(sharedPool)));
#endif
#endif
    memory("snapshot");
    ASE_LOGF("camera_ready pid=0x%x yuv=%d capacity=%u fb_count=1 xclk=20000000\n",
        unsigned(sensor->id.PID),int(yuv),unsigned(capacity));
    epoch=nowUs();ready=true;
}
#if defined(ASE_COMBINED_DIAGNOSTIC)
static void cameraLoop(){
#else
void loop(){
#endif
    if(!ready){delay(1000);return;}
    const uint64_t begin=nowUs();
    camera_fb_t* fb=esp_camera_fb_get();
    const uint64_t received=nowUs();
    maxTo(waitMax,received-begin);
    if(!fb){++missing;}
    else{
        lastW=fb->width;lastH=fb->height;lastLen=fb->len;lastFormat=int(fb->format);
        const bool valid=ase::cameraFrameOK(fb->buf,fb->width,fb->height,fb->len,fb->format==format,yuv);
#if ASE_CAMERA_SHARED_POOL
        bool published=false;
#endif
        if(valid){
#if ASE_CAMERA_SHARED_POOL
            uint64_t acceptedStamp=0;
#endif
            const auto sec=fb->timestamp.tv_sec;
            const auto usec=fb->timestamp.tv_usec;
            if(sec>=0 && usec>=0 && usec<1000000){
                const uint64_t stamp=uint64_t(sec)*1000000+uint64_t(usec);
                if(stamp && stamp<=received && (!lastStamp || stamp>lastStamp)){
                    maxTo(ageMax,received-stamp);lastStamp=stamp;
#if ASE_CAMERA_SHARED_POOL
                    acceptedStamp=stamp;
#endif
                }else ++badStamp;
            }else ++badStamp;
            if(lastReceive)maxTo(gapMax,received-lastReceive);
            lastReceive=received;
            const uint64_t copyStart=nowUs();
#if ASE_CAMERA_SHARED_POOL
            published=sharedPool.publishCopy(fb->buf,capacity,acceptedStamp,received);
            if(published)++sharedPublished;else ++sharedFailed;
#else
            std::memcpy(snapshot,fb->buf,capacity);
#endif
            maxTo(copyMax,nowUs()-copyStart);
            ++ok;
        }else ++invalid;
        esp_camera_fb_return(fb);
        maxTo(holdMax,nowUs()-received);
        // Only touch our copy, after returning the borrowed driver buffer.
        // Never print or store image bytes.
#if ASE_CAMERA_SHARED_POOL
        // Independent image-probe comparison owns client 1; camera never reads it.
#if !defined(ASE_IMAGE_PROBE)
        // Deliberately sequential probes in this target diagnostic. Host test
        // covers concurrent leases; independent ESP tasks are a later gate.
        if(published){
            // In the patch comparison target, client 0 belongs exclusively
            // to the independent task. Client 1 stays a lightweight probe.
#if defined(ASE_PATCH_TASK_DIAGNOSTIC)
            for(size_t c=1;c<2;++c)
#else
            for(size_t c=0;c<2;++c)
#endif
                if(sharedPool.read(c,[c](const uint8_t* d,size_t,const SharedPool::Frame& f){
                    sample=d[0];
#if defined(ASE_CAMERA_PAIR_DIAGNOSTIC)
                    if(c==0){
                        const uint64_t start=nowUs();
                        probePair(f,start);
                        maxTo(pairMax,nowUs()-start);
                    }
#else
                    (void)c;(void)f;
#endif
                })) ++sharedReads;
        }
#endif // !ASE_IMAGE_PROBE
#else
        if(valid)sample=snapshot[0];
#endif
    }
    const uint64_t now=nowUs();
    if(now-epoch>=1000000){
        ASE_LOGF("camera window_start_us=%llu window_end_us=%llu interval_us=%llu valid=%u invalid=%u missing=%u bad_timestamp=%u w=%u h=%u len=%u format=%d wait_max_us=%llu copy_max_us=%llu hold_max_us=%llu valid_receive_gap_max_us=%llu driver_age_max_us=%llu\n",
            ull(epoch),ull(now),ull(now-epoch),unsigned(ok),unsigned(invalid),unsigned(missing),unsigned(badStamp),
            unsigned(lastW),unsigned(lastH),unsigned(lastLen),lastFormat,ull(waitMax),ull(copyMax),
            ull(holdMax),ull(gapMax),ull(ageMax));
#if ASE_CAMERA_SHARED_POOL
        ASE_LOGF("shared window_start_us=%llu window_end_us=%llu published=%u failed=%u reads=%u\n",ull(epoch),ull(now),unsigned(sharedPublished),unsigned(sharedFailed),unsigned(sharedReads));
        sharedPublished=sharedFailed=sharedReads=0;
#if defined(ASE_CAMERA_PAIR_DIAGNOSTIC)
        ASE_LOGF("pair_diag seed=%u candidate=%u sequence=%u time=%u stale=%u no_epoch=%u epoch_change=%u gap=%u ready=%u unavailable=%u max_us=%llu calibrated=0\n",
            unsigned(pairReasons[0]),unsigned(pairReasons[1]),unsigned(pairReasons[2]),unsigned(pairReasons[3]),
            unsigned(pairReasons[4]),unsigned(pairReasons[5]),unsigned(pairReasons[6]),unsigned(pairReasons[7]),
            unsigned(pairReady),unsigned(pairUnavailable),ull(pairMax));
        for(auto& n:pairReasons)n=0;
        pairReady=pairUnavailable=0;pairMax=0;
#endif
#endif
        memory("window");
#if defined(ASE_COMBINED_DIAGNOSTIC)
        ASE_LOGF("camera_task core=%d stack_hwm_bytes=%u prev_log_wall_us=%llu\n",
            int(xPortGetCoreID()),unsigned(uxTaskGetStackHighWaterMark(nullptr)),ull(prevCameraLogWall));
        prevCameraLogWall=nowUs()-now;
#endif
        epoch=now;ok=invalid=missing=badStamp=0;
        waitMax=copyMax=holdMax=gapMax=ageMax=0;
    }
    delay(1);
}

#if defined(ASE_COMBINED_DIAGNOSTIC)
// Single producer owns SCCB0, camera driver and pool. No M5 APIs here.
// No forced deletion/restart: on initialization failure remain parked until reset.
static void cameraTask(void*){
    ASE_LOGF("camera_task_started core=%d\n",int(xPortGetCoreID()));
    cameraSetup();
    if(!ready)ASE_LOGLN("camera_task_init_failed; imu remains independent; reboot to retry");
    for(;;)cameraLoop();
}
bool aseStartCameraTask(){
    // Stack depth in ESP-IDF is bytes. This is a comparison setting, not a tuned size.
    return xTaskCreatePinnedToCore(cameraTask,"ase_camera",8192,nullptr,1,nullptr,0)==pdPASS;
}
#endif
