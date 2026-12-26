# 131: 実FreeRTOS 2core live snapshot・replay/reset診断

2026-12-26 JST。開始main ab57388fcdef69b58c20591fb9b648272d637674。README、AGENTS、PROJECT_POLICY、TINY_NN、research索引、130、live replay/mailbox/history/lifecycle/nominal、target smokeを確認。

## 前回CI
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51876950145 は全24 jobs success。実リポジトリヘッダのhost logで10万書込・30万読取（266864 valid / 33136 invalid）、value 64B、mailbox 104Bを確認。比率はスケジューリング依存で実機有効率ではない。owner-queue-smokeのtarget buildも成功、実行ではない。

## 問いと変更
実ESP-IDFのspinlockで、owner側のreplay/resetと別coreの読取が一貫するか。独立診断のwake-smoke task(core1)と固定stack reader(core0)に、実CloneGyroHistory/CloneLifecycle/makeCloneLiveOutput/CloneLiveTargetMailboxを接続した。IMU値・時刻は合成。2静的binary semaphoreによる有限2秒の同期で6境界（epoch1 replay、reset後空履歴、epoch2回復、鮮度棄却、旧epoch棄却、断絶履歴失敗）を検査する。1.2rad/sから0.2rad/s biasを引いた5msのz回転、q=[cos(.0025),0,0,sin(.0025)]を各成分1e-6で照合。reset前に無効値をpublishし、失敗結果も必ずpublish。実clockは変えずownerに閉じる。

さらに4096書込/4096読取のburst（64操作ごとに1tick block）を両coreで行い、世代/時刻/quaternionの完全な組かzero invalidのみを許す。最後に4096番を独立確認。開始・終了の同期はあるが実際の同時競合量を保証しない。最大API elapsed usを各coreでesp_timer_get_timeにより取得（preemption・計測オーバーヘッド含む）。スピンロック保持時間やCPU占有率ではない。タスク/セマフォの静的領域は成功・異常時とも再利用せず、相手を強制削除しない。異常時は同期timeout又はFAIL、資源は静的に残る。診断は本番融合loopではない。

## 資源・精度
診断のみ追加stack 4096B、TCB 1、binary semaphore 2とhandle 2、mailbox 1（64B値+portMUX）、owner局所history/lifecycleとstack。実target sizeof/stack high-water mark未取得。追加画像0B、本番task/CPU増加なし。4096×2×64=524288Bのpayload理論コピー量（無効値もコピー、境界試験と追加copyは除外）。仮に200Hz公開+1000Hz読取で各1000cyclesなら2core全体0.25%、片core0.5%だが実測なし。5msの角度0.005rad=0.28648度、成分許容差は算術検査であり姿勢精度保証ではない。burstは200Hz/1kHzの周期試験とは異なる。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （pinned task、stack bytes）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （SMP/critical section）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-guides/performance/speed.html （idle starvationを回避）
- https://docs.m5stack.com/en/core/AtomS3R-CAM
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ab57388fcdef69b58c20591fb9b648272d637674/include/clone_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ab57388fcdef69b58c20591fb9b648272d637674/include/clone_live_snapshot_freertos.hpp

## 次
新規target build/実行は未確認。実200Hz/1kHz周期・遅延・履歴不足率の計測、本番ownerのreset/replay/publish直列化、長時間3D雑音付き比較。実機未接続、基本方針・本番firmware不変。
