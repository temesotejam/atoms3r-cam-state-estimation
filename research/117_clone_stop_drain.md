# 117: 協調停止のACK drainとworker終了許可
2026-12-25 JST。開始main e37821c427b831677837803c5adb9bdca9205c38。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、116、実owner mailbox/transaction、pump、timed wait/通知/期限、platformioを確認。116 CI全24 job success（owner-queue-smoke含む）: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51775994049 。実機未接続。

## 問いと既存コード監査
停止通知でworkerを即時終了させると、要求がqueueに残る、ACK再送待ちが消える、ownerが永久にdrainingとなる恐れがある。clone_owner_mailbox.hpp はworkerのreply成功時にworker keyを消去、clone_worker_pump.hpp はその後pendingを解除。clone_pipeline_wake_worker.hpp はさらにその後に通知する。別コアのownerはACK公開直後（workerのsend epilogue完了前）にACKを消費し得る。owner state idleだけではtask終了・queue破棄の根拠にならない。既存transactionのresetはepoch更新と論理clone破棄であり、物理所有権の回収とは異なる。

## 設計案（未実装）
1. ownerだけが停止要求をラッチし、新規dispatchを閉じる。撮影tag gateも閉鎖する設計とし、撮影publisherのquiesceは別途確認。
2. outstanding requestをworkerが処理し、全lease解放後に一致するACKを返す。停止中は視覚補正せず論理clone/bankを無効化する。既存mailboxのpollで一致ACKを回収。時計異常・不一致・queue faultを成功扱いしない。
3. ownerがdispatchを閉じ、mailbox idleを確認した後にworkerへ終了許可を公開する（同期済みlevel flag、通知はhintのみ）。workerはstep境界でのみ許可を検査し、ACK pendingのまま終了しない。workerはowner stateを直接読まない。
4. workerは全共有資源への最後のアクセス後に停止完了をrelease公開、ownerはacquireで確認する。実taskの終了・通知送信元・queue/TCB寿命は別のjoin/quiesce契約で確認してから破棄。許可・完了は通常request通知と独立した状態とし、通知消失時も有限待機で再確認する。
5. 永続ACK失敗・時計故障・worker hangでは停止を保証できない。期限超過は診断と新規dispatch禁止に使用し、強制lease/queue再利用は禁止。強制task削除を正常停止にしない。

一次資料: ESP-IDF v4.4 ESP32-S3 FreeRTOS https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html ; upstream task.h https://github.com/espressif/esp-idf/blob/master/components/freertos/FreeRTOS-Kernel/include/freertos/task.h （上流commit未固定、対象バージョンとの差は未監査）。通知はpending保持されるが通知の到着自体は所有権移譲や終了の証明ではない。外部コードコピーなし。

## 合成検証
tests/clone_stop_drain_model.js を今回JavaScriptで実行。停止要求・request受信・lease解放・ACK失敗/公開・送信epilogue・owner回収・終了許可・worker停止・owner確認の有限順序を幅優先全探索。開始時request有無×ACK失敗0〜4回。新規dispatchは初期request以外に生成しない。ACKとrequestは単一slot、正しいticket/時計、有限回失敗後成功、各有効eventの進行を仮定。pollや通知のstutter、実メモリ順序、時刻、キャンセル、publisher停止、OSの公平性はモデル化しない。
```json
{
  "scenarios": 10,
  "safeStates": 135,
  "safeEdges": 180,
  "safeTerminal": 10,
  "safeBad": 0,
  "safeStranded": 0,
  "permitDuringEpilogue": 5,
  "naiveBad": 50,
  "naiveStranded": 20,
  "counterexample": [
    "owner stop (close dispatch)",
    "worker exits"
  ]
}
```
各シナリオ内で状態を重複排除し、合計値はシナリオ間重複を含む。bad/strandedは状態数であり確率ではない。owner回収後かつworker epilogue前にpermitが立つ状態も観測。停止境界を守る方式でbad/strandedは0、即時停止方式には反例。有限グラフの性質であり実並行taskの証明ではない。

## 資源・時間・精度
設計案: owner stop latch、worker permit、worker completeを各32bit同期値と仮定すれば主要状態12B（ABI/同期実装/診断別）、画像バッファ追加0B、FP演算0。通常時各worker/owner stepにlevel flag確認を追加。仮に最大290回/s・各1000 cyclesとすれば240MHz×2の0.0604%（停止追加通知・OS・競合除外、実測ではない）。再試行2ms、理想1kHz tick、失敗4回なら最後の失敗完了からではなく初回失敗から成功まで最大約12ms（4×(2ms+999us)、送信時間/スケジューラ除外）。停止時の全体時間は残存画像処理＋ACK再試行＋owner回収＋permit確認＋worker完了＋joinであり上限未測定。画像精度への直接変更なし、停止中の視覚更新は棄却予定。実機CPU/RAM/精度・実RTOS停止未測定。

次: 固定容量C++ handshake、実mailbox/pump回帰と時計/不一致/永続失敗注入、tag gateとpublisher quiesce、owner/worker本体loop、遅延姿勢予測。既存本番コード、設定、基本方針を変更しない。
