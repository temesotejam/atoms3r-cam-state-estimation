# 195: 400Hz producer / 1kHz consumerの別core計測
2026-12-29 JST。開始main 32bb0f6e5112338d84ab363f10dd95ef9a061a55。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#194、実transaction/slot/latch/adapter、control probe、platformio/CIを確認。#194 run 52455095333は26/26 jobs success、pose-use-smoke job 162270244030はRAM 18,904/327,680B、Flash 270,701/3,342,336Bのリンク時報告。実機実行なし。

## 問い・設計
単一task smokeでは測れなかった共有spinlock競合と、400Hz更新中の1kHz利用期限の達成率を分離できるか。独立pose-use-cross-core環境でcore0 producer 2,500us、core1 consumer 1,000us、各priority1、5秒の絶対release grid（2000/5000枠）。esp_timer task callbackは通知のみ、通知は起床ヒントであり時刻で最新枠のみclaim、欠落はskip、古い枠を追走しない。各タイマーの起動位相は独立し、release gridは共通。実際の開始遅延は計測対象。producerは合成静止姿勢を同じlockでpublish、consumerは既存実型capture/prepare/commit/consume、prepareはlock外、consumeはeffectUpperUs=0の論理評価のみ。新しいpublishで古いprepared ticketが無効になることも正しい棄却。実IMU/履歴/driver/カメラは未接続。初期化はtask作成前、ownerとpolicyは試験中固定。

## 計測と検査
各workerが自身のcore専用の集計を持ち、lock直前/取得後/解放直前のesp_timer_get_timeで回数・sum・maxを採る。待ち区間は取得前のpreemptionを含み、純spin時間ではない。保持区間は計測/集計の一部を含むが最後の集計と解放処理を含まない。時計はus量子化、WCETや非計測版の時間を保証しない。producerはpublish失敗、consumerはcapture/prepare/commit/consume失敗を別集計。各workerで slots=claimed+skip、claimed=ontime+late+sum(rejects) を確認する。ontimeは呼出から戻った後の時計も期限内である場合。論理認可率と物理制御効果は別。通知合算、timeout、responseMax、stack余裕も出力する。5秒後timer stop、taskはsuspendしtimer callback参照の寿命を保持。途中の生成/start/stop失敗は無効試験としてログを確認する。実行は1 boot 1回。

## 定量評価（理論・合成）
毎秒最大3400 lock (400+3*1000)、5秒で17000回。1回の取得+保持が2/5/10usならdual core合計の0.34/0.85/1.70%相当の区間時間。待ち前preemptionを含む場合はCPU実使用率でない。esp_timer callback、prepare、task scheduling、I/O、その他は除外。計測集計は7 uint64_t*2=112B（padding/実ABI未測定）、画像0B。task stack指定4,096B*2=8KiB（診断専用、TCB/timer/heap別）、初期task/timer動的確保あり、各反復での明示確保なし。精度は静止合成のみ、真値比較なし。

理想時刻モデル: 全phase 0..2499us、consumer 5枠（5msの最小共通周期）で、capture後からcommitまでの経過Dの間に新publishが一度でもあれば棄却。publish同時刻はpublish先行と仮定。下記JSをこの回に実行、各Dで12,500条件。
```js
for(const d of [50,100,250,500,1000]){
 let bad=0,min=5,max=0;
 for(let phase=0;phase<2500;phase++){
  let n=0;
  for(let i=0;i<5;i++){
   const age=((i*1000-phase)%2500+2500)%2500;
   if(age+d>=2500)n++;
  }
  bad+=n; min=Math.min(min,n); max=Math.max(max,n);
 }
 console.log(d,bad,min,max);
}
```
| D (us) | 棄却数/12500 | 位相平均 | 5枠中 min..max |
|---:|---:|---:|---:|
|50|250|2%|0..1|
|100|500|4%|0..1|
|250|1250|10%|0..1|
|500|2500|20%|1..1|
|1000|5000|40%|2..2|
実機棄却率ではない。D=1000では実deadlineの余裕もなく、モデルはそれを考慮しない。consume前に新publishされる場合も別。D短縮とticket更新頻度のtradeoffを計測で切り分ける。特に100usでも固定位相では0または20%棄却となるため、短い一回の試行を一般化しない。phase変更・長時間・camera負荷を次回比較する。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/freertos-smp.html (pinned task、stack byte単位、critical section制約)
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html (task dispatch/遅延/skip、timer分解能)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52455095333

新規target CI登録済み、結果と実機実行は未確認。実camera/IMU/owner retirement/driverは未統合。次は新CI確認、計測分布・phase sweep、同一条件でcamera workload有無の比較と実機試行手順。既存smoke・本番・基本方針変更なし。
