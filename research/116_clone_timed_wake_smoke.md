# 116: 実FreeRTOS timed worker adapter の独立target smoke
2026-12-25 JST。開始main 7e307e7d2fe3356e7caf6ec7e41c68656d8dfe93。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、115、実pump/期限/通知adapter/target設定を確認。115 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51769848283 。

## 問い・資料
通常通知がpendingの状態でACK再試行をvTaskDelayにより待つとき、通知を失わず、時刻gateとpumpの単一処理契約を保てるか。実際の待機APIを独立診断envでコンパイル・実機確認可能にする。ESP-IDF v4.4 FreeRTOS API: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html ; esp_timer: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html 。上流commit未固定、外部コードコピーなし。

## 変更
既存owner-queue-smokeの専用task/4KiB stackを再利用。fake mailboxで送信2回失敗、3回目成功、初回失敗後に自身へrequest通知を設定。実esp_timer_get_timeとconfigTICK_RATE_HZ、cloneTimedWait、cloneExecuteTimedWait、stepTimedCloneWorkerを接続。待機後に絶対期限を再検査、期限前には送信しない。成功時ACK bitを自身へ通知し、通常通知待機へ戻った際にrequest|ackが残存することを検査。最大32反復の診断限定。異常終了時に破棄されるのはfake ACKのみ、実leaseなし。実owner/workerの並行停止や実mailboxのエラー注入ではない。late_lower_usはstep直前clockでの遅れの下限（厳密な送信時刻ではない）。実機では owner_timed_wake_smoke PASS とdetailを記録する。

## 合成検証
tests/clone_timed_wait_tick_model.js（JavaScriptを今回実行、nodeでも再現可能）。理想tick境界、cap2、2回失敗→3回目成功、通知bit保持を仮定、送信37usの仮定。各tick位相を1us刻み全走査。
```json
{
  "cases": 60000,
  "waits": 141489,
  "early": 21489,
  "maxLate": {
    "100Hz/500us": {
      "maxLateUs": 9999,
      "maxWait": 2
    },
    "100Hz/1000us": {
      "maxLateUs": 9999,
      "maxWait": 2
    },
    "100Hz/2000us": {
      "maxLateUs": 9999,
      "maxWait": 2
    },
    "100Hz/5000us": {
      "maxLateUs": 9999,
      "maxWait": 2
    },
    "250Hz/500us": {
      "maxLateUs": 3999,
      "maxWait": 2
    },
    "250Hz/1000us": {
      "maxLateUs": 3999,
      "maxWait": 2
    },
    "250Hz/2000us": {
      "maxLateUs": 3999,
      "maxWait": 2
    },
    "250Hz/5000us": {
      "maxLateUs": 3999,
      "maxWait": 2
    },
    "1000Hz/500us": {
      "maxLateUs": 999,
      "maxWait": 2
    },
    "1000Hz/1000us": {
      "maxLateUs": 999,
      "maxWait": 2
    },
    "1000Hz/2000us": {
      "maxLateUs": 999,
      "maxWait": 2
    },
    "1000Hz/5000us": {
      "maxLateUs": 999,
      "maxWait": 3
    }
  }
}
```
モデルはFreeRTOSの実行ではなく、通知保持はモデル上の仮定。OS遅延、割込み、コア競合、実送信時間は含まない。tick 1kHzなら位相による遅れは最大999us以下、100Hzなら最大9999us以下のモデル。実機で遅延分布を測定する必要がある。追加画像0B、追加タスク/stack 0B（既存診断タスク再利用）、fake payloadと局所変数のみ追加。既存本番adapterの演算量・RAMは不変、CPU/stack高水位・精度の実測なし。ローカルgit接続DNS失敗。新規target build/実行未確認。

次: 新CIでtarget buildを確認、実機で通知保持・待機遅延を測定。実owner/worker task loopへの接続、協調停止とACK drain、owner期限優先処理、遅延姿勢高周期予測、長時間3D評価。基本方針・本番設定は変更しない。
