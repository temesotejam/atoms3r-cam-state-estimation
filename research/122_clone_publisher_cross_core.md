# 122: 実2core publisher停止の同期境界診断
2026-12-26 JST。開始main 65c68debf212db98eb8ed88155a1d6671037449e。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、121、publisher guard、capture tag gate、wake adapter、owner_queue_smoke、platformio.ini を確認。121 CI 24/24 success（owner-queue-smokeを含む）: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51813790868 。実機未接続。

## 問い
同一taskでcloseを注入した121から一歩進め、別coreのownerがpublisher callback中に閉じても、queue・通知先を退役させずに済むか。実IDF APIで順序を強制する診断を作る。ownerはcore1、producerはcore0へ固定し、双方でcore IDを確認する。共有camera/IMUの実driverは未接続。

## 診断
既存静的capture queue/tag/endpoint/guardとowner taskを再利用。追加の静的producer taskと2 binary semaphoreは診断専用。start→checkpoint→resume→completionの4 handoffを各phaseで実行する。checkpointは (0) tag finish後、(1) queue overwrite後、(2) notify復帰後。producerはguard callback内で停止し、ownerはclose・quiescent拒否・detach拒否・新規admission拒否を検査してresume。producerのcallback/guard release完了後にのみcompletionを通知。ownerはqueue/通知bitを回収、同一tag epoch/calとseqを照合しdetach。三回のattach/detachでtag変更不要。通知slot0はcaptureだけに使用し、手動clearしない。semaphore待機は2000ms相当tick、mux外。失敗時はownerを生存させ、閉鎖・静的資源保持、producerは有限待機から自己終了する設計。失敗時に強制削除・再利用しない。永久ハングやOSの無進行まで保証しない。成功時もproducerの静的stack/TCBは再利用しない。completionはendpointへの最終アクセス終了でありOS task回収の証明ではない。

## 一次資料
- ESP-IDF v4.4.7 ESP32-S3 FreeRTOS API: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html （静的task/byte stack、core affinity、静的binary semaphore、有限待機）。
- ESP-IDF v4.4 ESP32-S3 API: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html
上流commit未固定、外部コードのコピーなし。既存PlatformIO espressif32@6.7.0/Arduino設定は維持。

## 評価
予定3 phase、12 semaphore handoff（12 give/12 take）、3 queue overwrite・3 capture notify・3 detach。実機計測ではない。追加診断予約RAM = 4096 B stack + sizeof(StaticTask_t) + 2*sizeof(StaticSemaphore_t) + 2*sizeof(SemaphoreHandle_t) と配置padding。32bitならhandle 8 B、固定部分4104 B、TCB/sem実サイズ未測定（起動ログで表示）。追加画像buffer 0 B。FP演算0。診断用task/semを本番へ持ち込むことは提案しない。仮に同じhandshakeを30Hzで常時行うなら4 give+4 take×30=240 API calls/s、1回1000cycleという仮定では0.05%（2core全体）だが、context switch/待ち/競合を除外するため実測値・上限ではない。通常本番はguardのみ。姿勢精度への直接的変更なし、実測なし。
ローカルにpioなし、git ls-remoteはDNS解決失敗。新規target build/実行は未確認。既存CIのowner-queue-smokeでビルド確認予定。強制順序の非同期試験であり無作為競合、実時間のspinlock競合、実camera/他app同時使用、姿勢精度は検証しない。基本方針、本番firmware、CI設定は変更しない。

## 次
新CIと実機診断、停止中visual棄却のowner統合、永久障害隔離、実worker/owner loop、現在時刻への姿勢予測と長時間3D評価。
