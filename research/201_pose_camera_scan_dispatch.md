# 201 独立共有画像走査タスクのcore配置比較
2026-12-29 JST / parent b8d186acf8320666ca21d4ad720e495248c26186

## 問い・確認
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#200、pose_camera_load/slots、locked/shared_camera_pool、pose_use_cross_core、platformio、CIを確認。#200 CI run 52509845717 全29 jobs success（新規camera/scan ESP32 build含む、実機ではない）。https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52509845717
既存のmode 2直列scanと同じQQVGA/10Hz/5s/4slot poolを使い、別task scanをcore0またはcore1に配置したとき、姿勢400Hz/1kHzの期限と画像処理期限を比較する。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2x240MHz、8MB PSRAM、GC0308最大30fps、Y8実機未確認）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html （task pinning、direct task notification、stack bytes）
- https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h （fb_get/return、現行master、固定旧SDKと同一ではない）
- 固定SDK参照 https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/include/esp32-camera/driver/include/esp_camera.h

## 実装
mode3 core0 / mode4 core1（priority1、4096B stack）追加、mode0/1/2を維持。producerのみdriver fbを所有しコピー後returnして通知。通知はwake hintでありframe identityでない。client1が最新pool leaseのみ取得、sequence重複・受信時刻が別slotの画像は走査しない。処理終了期限は厳密に同一100ms slot内。走査開始後は完了してleaseを返す。通知合流/期限切れ/重複/空/失敗/期限内・外を集計し、受信から開始と走査壁時計時間を別histogramにする。producerのontimeはmode3/4では取得+publishのみで、scanのontimeと区別。publishとnotifyの間の先行取得は許容（pool copy完了済み）。新しいqueue/payloadコピーなし。producer doneとscan doneをrelease/acquireで確認してから全ログ出力。task生成失敗はcreated=0で無効。taskはparkし再起動まで再利用なし。driver getが戻らない場合の監督timeoutは未実装。scan通知の合流件数には終了通知を含むためフレーム欠落数とはみなさず、published-scannedを別に評価する。

## 合成モデルと予算
整数時刻モデルをV8上で実行: 5600条件、4slotのlatest+2client除外 100組合せ、assert全PASS。モデルは100ms周期50件の理想publishと固定dispatch/scan時間、RTOS/DMA/lock/実カメラを含まない。20ms位相+1ms dispatch+5ms scan: {"ok":50,"late":0,"expired":0,"unseen":0}。95ms位相で同じ処理: {"ok":0,"late":50,"expired":0,"unseen":0}。20ms位相+1ms dispatch+120ms scan: {"ok":0,"late":40,"expired":9,"unseen":1}。同一平均負荷の保証ではなく期限・最新優先の説明。固定4slotは一writer予約前にlatest+2readerが最大3slot占有するので少なくとも1slot空く（ID枯渇/異常除外）。実poolを置換しない。
追加画像payload 0B（既存4x19200B PSRAM）、2hist 128B、追加stack指定4096B、その他task metadata/報告/アラインメントは別。10 scan/sを仮定し1/5/20msの走査CPU時間はdual全体0.5/2.5/10%。実測ではなく、壁時計時間をCPU時間と同一視しない。精度改善の主張なし。

## 次・未検証
新規C++ target/CI、実機カメラ、実core scheduling、通知競合、CPU占有、実姿勢精度未確認。CIでモデルと2追加envを実行予定。実機で各mode複数boot、pose p95/p99/skip/reject、camera capture ontime、scan ontime/50、published-scanned、heap/stackを比較。画像走査は他アプリ代理の単純全画素走査。実際の追加アプリの処理負荷は未規定。基本方針/本番不変更。
