# 194: task-context spinlock adapter と独立ESP32-S3 smoke
2026-12-29 JST。開始main e1e144e9286a5b7ec75f37fc7d75b05f8347be67。README/AGENTS/PROJECT_POLICY/TINY_NN、全研究索引、#193、実transaction/slot/policy/既存spinlock/CI/platformioを確認。#193 run 52446974079 は25/25 jobs success。
 
## 問い
#193の「取得後に時計を読む」をAPIの利用規約だけでなくadapterで強制できるか。producer/consumerが同一lockを使うことは依然として上位の契約。capture/commit/consumeだけをRAIIで直列化し、prepareは不変copyからlock外で実行。負のclockは拒否し、falseでもlock解放、既存出力不変の契約を維持。owner/policy/slot/mailbox/lock/clockは参照で保持、寿命と内部RAM配置は呼出側責任。別lockや退役後参照、ISR、driver出力を許す設計ではない。
 
## 検証
実ThermalPoseSnapshotのhost試験を追加。疑似lockが取得時に時計を進め、clock呼出位置と解放をassert。3時刻原点×2段階×6事象×6遅延（負値、0,40,59,60,61us）×3効果reserve=648条件、期待108採用、負時計108条件全棄却。別途負時計captureも拒否する。正常advanceのみ許容しgap、policy更新、owner更新、retained置換を拒否。実行結果はCI確認後に追記。mockはスケジューラや競合を再現しない。
ESP専用adapterは既存CloneCaptureTagSpinLockとesp_timer_get_timeを使う。独立pose-use-smoke環境を追加、512 synthetic trialで実時計を使用。ログはlock外。単一タスクなのでコア間競合は未測定。期限超過はready/accepted差等として残す。gap後の拒否確認はcommit成功分のみ。effectUpperUs=0は論理的consumeのみ（物理出力なし）。APIの前後で測るelapsed maxはwait/holdの分離値でもWCETでもない。新環境はビルドCI登録、実機で実行するまで結果なし。
 
## 資源・精度（理論）
adapterは6参照、32bit pointerと仮定して24B（ABI/sizeof未測定）、既存payload容量変更なし、追加画像0B、動的確保なし。計算量O(1)。毎秒3400取得、保持2us＋spin待ち平均1usと仮定すると10.2ms core-time/s、2コア合計0.51%。待ち5usなら1.19%。保持・待ちの単純加算モデル、実測ではない。追加100usの利用遅延は10rad/s一定角速度で0.0573degの回転量。実際の推定誤差は#186の予算と運動条件に依存する。
 
## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、8MB PSRAM）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/freertos-smp.html （Critical Sections / Restrictions）
- https://github.com/espressif/esp-idf/blob/v4.4.7/components/esp_timer/src/esp_timer_impl_systimer.c （GitHub取得blob b279ab213d6f3ecfd1cb9e6d507de43ae937a35a、esp_timer_get_time alias はsystimer HAL読み出し、alarm設定のspinlockとは別。HAL下位実装/実SDKバイナリ/実測WCETは未確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52446974079
 
次: 新CI確認、実2タスクと同一lockへのproducer統合、wait/hold個別計測、カメラ併用時の期限達成率。基準実装・方針は変更なし。実機・実画像・制御ドライバ未接続。

Smoke source review: quality latch initialize() is one-shot (generation must be zero). Each synthetic trial now creates fresh local slot/policy/mailbox/adapter, retaining the boot-wide counter and mux; no outstanding work survives a trial. This is not the real owner-retirement protocol. Stack usage remains to be measured.

## Host CI追記
run 52455021758 / job 162270002151、checkout c54505b6b2e1039b8aa1390a44f31979ac6f98a0 のログを確認。g++ 13.3.0、通常・ASan+UBSanとも `adapter cases=648 accepted=108 negative-clock=108 clockReads=1693 hostAdapterBytes=48`。期待一致、既存回帰を含むjob成功。後続8e8fd39374d005111da243f84ef1e6f0e0ef5c76はsmoke/reportのみ変更、最終target buildは未確認。host sizeofはESP ABI値ではない。
