# 124: publisher/owner/worker協調停止と故障隔離の統合契約
2026-12-26 JST。開始main 60ec4047c3cc6186239298133da381e82f39fff9。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、123、clone_stop_drain.hpp、clone_publisher_guard.hpp、clone_owner_transaction.hpp、clone_owner_transport.hpp、clone_owner_mailbox.hppを確認。123 CI 24/24 success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51828480916 （host回帰とESP32-S3ビルド、実機動作ではない）。

## 問い
各停止部品が個別に正しくても、どの条件を揃えれば共有カメラを稼働させたまま姿勢推定側の資源を再利用できるか。ACK受理、publisher退役、worker epilogue、ownerの最終アクセス、外部通知送信元、OS上のtask/TCB寿命は別の証明である。

## 統合契約（提案、未実装）
単一ownerイベントで publisher.close、stopVisual、stop drain request を直列化し、新規capture dispatchを禁止。停止以前に採用済みの視覚補正は取り消さない。進行中publisherの通知まで完了させる。ownerはIMUの期限を優先し、matching ACKを回収。停止後は視覚観測を採用しない。mailbox idleのみでは解放不可。queue integrity faultをstickyに隔離し、新規要求/再登録/強制queue resetを禁止する。期限超過は診断であって解放権ではない。単なる遅延なら後の正常なdrainによって回復可能だが、integrity faultでは別途完全停止・再初期化手順が必要。
worker終了許可はmatching ACK消費後（または元々idle）に発行し、workerは通知epilogue後の境界でquiescentを公開。publisherと他通知元の退役、ownerの最終アクセス、worker quiescent、OSのtask寿命の独立確認を全て満たして初めて解放。ownerは視覚pipelineへのアクセスのみ終了し、IMU推定を継続する。OS退役確認は抽象入力であり、実際のTCB/stack再利用を保証するAPIを今回実装していない。安定したcamera guardと他appは維持。通知元の列挙・閉鎖・最終アクセス確認を別契約にする。

## 再現可能な有限状態探索
node tests/clone_stop_integration_model.js。今回V8上で同じ関数を実行。
初期状態は直列化された停止イベント直後。8種類のworker/ACK段階×publisherの残存3段階×外部送信元2条件、ACK送信失敗0/1/4回または永続（送信前の段階に限る）。単一request/producer、matching ACKのみ、有限状態の不可分遷移を仮定。timeoutとqueue integrity faultを独立に挿入。workerのOS退役証明は独立イベントとして表現。永続失敗は進捗のない状態（再試行self-loop省略）。不正解放への遷移数は確率ではない。baselineは比較用の意図的に弱い仮想実装（idleかつpublisher quiet、またはtimeoutで解放）であり、現行実装のバグ発生件数ではない。
結果:
```json
{
  "cases": 102,
  "baseline": {
    "states": 15888,
    "edges": 31980,
    "bad": 6120,
    "release": 6288,
    "lateRelease": 4800,
    "quarantined": 4908,
    "blockedHealthy": 0
  },
  "guarded": {
    "states": 9768,
    "edges": 25860,
    "bad": 0,
    "release": 168,
    "lateRelease": 84,
    "quarantined": 4908,
    "blockedHealthy": 0
  },
  "first": {
    "event": "free",
    "before": {
      "pub": 0,
      "sender": false,
      "w": 0,
      "pending": false,
      "ack": false,
      "retries": 0,
      "permit": false,
      "ownerDone": false,
      "timeout": false,
      "fault": false,
      "freed": false
    }
  }
}
```
安全側では不正解放0、timeout後の正常な退役経路あり。有限失敗・整合性正常の到達状態から解放への経路が存在することを逆探索で検査した（スケジューラ公平性・時間上限の証明ではない）。永続ACK障害またはsticky faultで解放しない。状態の合計は各初期条件別に数え、条件間の重複を含む。本モデルはメモリ順序、ISR、キュー破損、実際の通知・タスク削除を検証しない。

## 定量評価（設計仮定）
既存gate/stop latch/mailboxの状態を再利用する。追加候補: sticky faultとtimeout報告済みの2 bool、owner retirement/外部送信元の証明をbitmaskにまとめるならuint32_t 1個、計6B＋alignment（実装/sizeof未測定）。画像バッファ・追加タスク・浮動小数点演算0を目標。停止中の確認を200Hzで実行し1回1000 cyclesと仮定すると200k cycles/s、240MHz×2全体0.0417%、片コア0.0833%、1回4.17us。実際のlock/queue/OSコストを除外。通常時に停止確認ループを追加しない案。2ms ACK再試行なら永続障害でも理想最大500回/s、実際の負荷と停止時間は未測定、停止時間の有限上限なし。隔離された資源の占有量を別途記録すべき（再起動のたびに新規領域を割り当てない）。姿勢精度・周期・他appの実効余力は未検証。視覚停止後のIMU yaw driftは別問題。

## 一次資料
- ESP-IDF v4.4.5 ESP32-S3 SMP、他コア実行中taskの削除を避ける指針: https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html
- ESP-IDF v4.4 queue/notification API: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html
- M5Stack公式ハード仕様: https://docs.m5stack.com/en/core/AtomS3R-CAM
上流commit未固定、外部コードコピーなし。

## 次
統合owner停止adapterのC++実装と実header回帰（sticky fault、timeout後の復帰、owner/外部通知元の最終アクセス、OS退役は別証明）、実FreeRTOS診断への接続。その後は実owner/worker loopと現在時刻への高周期姿勢予測・長時間3D評価へ移る。基本方針、本番loop、CI設定の変更なし。実機未接続。
