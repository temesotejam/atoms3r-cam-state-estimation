# 121: publisher guard の実 FreeRTOS tag/queue/notify 接続診断
2026-12-26 JST。開始main 3dab60fe9a7106e10b83ade2b6e928f3b457bb76。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、119/120、capture tag gate/static queue、wake adapter、owner_queue_smoke、platformio.iniを確認。120 CI 24/24 success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51806401279 。実機未接続。

## 問い・設計
実ESP32-S3 APIへつなぐ際に、publisherの利用権をfinish後から通知復帰まで保持できるか。include/clone_publisher_guard_freertos.hpp は既存の CloneCaptureTagSpinLock (blob 00d9f95d61b70b2f3e4074d871f53af35deda8db) をロックポリシーとして再利用する。各インスタンスは別のmuxを所有し、ロックはネストさせない。内部RAMの安定した領域、task context限定。画像/driver/queue/notify/待機はロックの外。ISRや強制task削除は対象外。

src/owner_queue_smoke.cpp の既存wake診断taskに publisherSmoke を追加。既存static queueとtagを再利用。通知slot 0はこの診断task専有、timedWakeSmoke成功後に開始。実tag begin/finish、xQueueOverwrite/xQueueReceive、xTaskNotify/xTaskNotifyWait に接続し、同一同期callback内で利用権保持を検査する。owner closeを (0) finish直後、(1) overwrite直後、(2) notify復帰直後 に同期的に挿入、いずれもcallback内のquiescent/detachを拒否することを期待。閉鎖後の新規admission拒否、共有tagが有効のまま、最新noticeの回収、通知bitの合流と回収、detachを検査する。各caseでinvalid seq=0も検査。再登録前のtag変更は診断ケース分離用であり、実共有cameraのsubscriber停止でtagを変える要求ではない。worker・他通知元・実camera leaseは存在しない診断であり、それらの退役を保証しない。停止時のqueue drainは姿勢補正を実行しない。本番の停止時visual棄却は別途統合する。

一次資料: ESP-IDF v4.4.7 ESP32-S3 SMP https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/freertos-smp.html (spinlock, interrupt disable scope, short critical sections, deletion); ESP-IDF v4.4.2同資料 https://docs.espressif.com/projects/esp-idf/en/v4.4.2/esp32s3/api-guides/freertos-smp.html 。PlatformIO固定は espressif32@6.7.0 / Arduino。Arduino 2.0.16 IDF4.4.7の対応は公開release転載 https://newreleases.io/project/github/platformio/platform-espressif32/release/v6.7.0 で確認、公式releaseページはweb取得不能。上流commit未固定、外部コードのコピーなし。

## 検証・資源
前回CI 24/24成功。今回のtarget smokeは未ビルド・未実行。診断予定は3 close境界、9 callback admission（3 invalid capture, 6 valid）、6 queue overwrite・6 notify、3 latest-only回収・3 bit回収。これはコードからの予定数で測定値ではない。実RTOS API呼出しだが実行は単一taskで、cross-core競合、実camera/IMU、実データ精度、停止時間、CPU負荷は未検証。ローカル環境にはpioがなくgit DNSも失敗したため、target buildは既存CIへ委ねる。
追加画像buffer 0 B、追加RTOS queue/task/stack予約 0（既存診断を再利用）。static endpointは32bit targetなら2 pointer=8 B候補、guardはpointer+2 bool+lock/padding。target sizeofを診断で出力するが未測定。追加FP演算0。30Hz正常時はguard begin/endで60区間/s、tag begin/finishの既存60区間/sと合わせ120区間/s。各区間1000cycle仮定で追加0.0125%（240MHz×2全体）、片core0.025%。全4区間は0.025% / 片core0.05%。待機/競合/OS/driver/queue/notify/stop pollを除外、実機性能の保証ではない。割込遅延は平均CPU比では評価できないため、次は実機で区間最大時間とIMU deadlineを測る。

## 次
新CIビルド確認、実2task/2coreの非同期stopとqueue/通知寿命検証、本番停止中visual棄却・永続障害隔離、実owner/worker loop接続、高周期遅延姿勢予測・長時間3D評価。既存基本方針・本番firmware・CI設定は変更しない。
