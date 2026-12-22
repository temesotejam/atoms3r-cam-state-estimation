# 052: 1kHz 模擬制御の通知と期限の設計
2026-12-23 JST。開始main a9e6d1a7fbb9cb258bd2edf3fe00cf17eb60617f。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、004、020、051、cpu_probe_schedule.hpp、cpu_probe.cpp、platformio.ini確認。051 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51133486924 は16/16 job success（host/ESP32 buildのみ、実機ではない）。

## 問い
100Hzの固定需要probeは1ms tickを最低1回blockする。004の固定Arduino 2.0.16 qio_opiヘッダは1000Hz tick、esp_timer ISR dispatch無効。従って1kHzでは単純な周期変更を避け、esp_timer task dispatchから専用taskに通知する設計を検討。vTaskDelay(1)はtick位相と処理時間に依存し、1ms期限や起動位相を保証しない。既存100Hzを置換しない。

## 設計案
core1に模擬制御worker 1個、priority2（比較用の暫定案、既存IMU loopを優先度上で妨げ得るためpriority1も別試験）、stack 4096Bを予約。esp_timer periodic 1000us、ESP_TIMER_TASK、skip_unhandled_events=true、callbackは専用taskへの通知のみ。通知は起床のヒントでありrelease数ではない。ulTaskNotifyTake(pdTRUE, portMAX_DELAY)で蓄積通知をまとめ、共通の64bit us時刻から最新slotをclaim、古いslotはskip、同slotの再通知は処理せずblock。通知の遅れが連続するとworkerを飢餓させる可能性があるため、有限演算・長時間連続稼働検出・停止条件を用意。タイマ停止/削除後にworkerを停止、初期化失敗は試行無効。callbackからI2C、ログ、浮動小数点処理を行わない。
タイマ開始前後の時刻をa,bとすると、実際の初回releaseは[a+1000,b+1000]と仮定（SDKの起点を確認する必要あり）。固定epoch区間に対し開始slotが両端で同じ場合のみclaimできる。終了が最早deadline以下なら確実pass、最遅deadline超なら確実miss、その間は曖昧。曖昧releaseで仕事を実行しない保守案は正しいslotを落とす場合がある。曖昧deadlineを成功と数えない。実装前に起点保証か絶対時刻releaseを別途検討。試験窓末の未実行slotを数え、未完了を成功に含めない。通知数を分母にせず予定slotを分母にする。既存100Hz probe、IMU/画像、ログ、カメラ同時利用を別条件で比較。

## JSホストモデル
tests/control_probe_notification_model.js の同一run関数をJSエンジンで実行、14 checks PASS（Node CLI未実行）。既知epoch、1,000予定slot、100usの仮定処理時間、workerが空けば即実行、時刻は合成。callback/RTOS実測ではない。最終窓では未claim slotをskipとした。通知がworker実行中に到着しても、次のclaimでまとめる。
| 条件 | 期限内 | miss | skip | 最大応答us |
|---|---:|---:|---:|---:|
| 40us通知遅延 | 1000 | 0 | 0 | 140 |
| 950us固定位相 | 0 | 1000 | 0 | 1050 |
| 4通知を次の通知まで遅延 | 996 | 0 | 4 | 140 |
| 1回だけ3300us処理 | 997 | 1 | 2 | 3340 |
950usはtick依存起床の位相に相当する仮想例で、実際のvTaskDelayの再現ではない。4遅延通知+正常通知が同時に届いても仕事は1回。epoch幅20usの6境界テストもPASS。通知個数だけを測るとdeadline不明。実機の割込み、タイマの内部挙動、コア間通知、優先度、計測ログはモデル外。

## 資源予算（仮定）
1jobを256 iteration×4 chunk=1024 iteration（051の整数kernelを利用）とする案。8–20 cycles/iterationなら8192–20480 cycles、240MHzで34.13–85.33us/job、1kHzで片core3.41–8.53%、2core全体1.71–4.27%。callback+通知+schedule overheadを仮に2000–6000 cycles/jobと置くと追加8.33–25us相当、全体0.42–1.25ポイント。合算は全体2.12–5.52%程度（異なるcoreにまたがるcycleの合計、wall timeとは異なる）。stack予約4096B（64KiB暫定目標の6.25%）、TCB/timer/診断は別、画像追加0B。計測自身が干渉する。精度の改善は未評価。1秒窓の予定slot、確実pass、miss、skip、曖昧、max応答、開始遅れ、通知まとめ件数、処理量、stack、IMU gap・pub_skipped、camera FPSとlog dropを測る。固定整数負荷で制御器全体を代表しない。

## 次
実装時にtimer開始起点と通知APIを固定SDKで監査し、別envの1kHz worker/回帰試験を追加する。追加画像clientと事前二重利用回避も継続。今回は設計・ホストモデルのみ、既存ファーム・基本方針変更なし。実機、ESP32ビルド、測定精度・CPU余力未検証。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html （task dispatch、遅延callback、skip_unhandled_events、2026-12-23確認）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html （通知/タスク、004参照）
- https://github.com/espressif/arduino-esp32/blob/2.0.16/tools/sdk/esp32s3/qio_opi/include/sdkconfig.h （004記録blob 9bcf112022f2bb88b879f7af553118b20f4e3b2a、今回の再取得は未実施）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、2026-12-23確認）
