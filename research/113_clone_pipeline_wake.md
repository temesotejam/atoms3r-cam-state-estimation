# 113: capture transactionとworker ACKの公開後通知接続
2026-12-25 JST。開始main 2860aae57c9d9d35a5566f4c5100f9e7bc42fadb。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、111/112、capture dispatch、owner transaction/mailbox、worker pump、通知/期限adapter、既存試験/CIを確認。112 CI 24/24 jobs success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51745786216 。

## 問い・原典
queue.send直後はownerのP/clone/lifecycle commit前であり、workerはowner状態を参照してはならない。通知をtransaction全体の成功後に追加し、ACK失敗再試行と通知失敗を区別できるか。ESP-IDF v4.4 ESP32-S3 FreeRTOS https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （eSetBits、pending notification、有限待機）。M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz×2、最大30fps）。2026-12-25公式確認、上流commit未固定、外部コードコピーなし。eSetBitsは有効なtask handleでpdPASSとされる。通知失敗注入は汎用adapterの契約試験であって実機失敗率ではない。

## 実装
clone_pipeline_wake_capture.hppはdispatchCloneCaptureがsentを返す場合にのみrequest bit通知、通知結果を別に返す。clone_pipeline_wake_worker.hppはpump.stepがcompleted/retriedの場合にのみACK bit通知、ACK公開後にpendingが解除済み。通知失敗でもdispatch/pump結果は変えず再送しない。workerはtimeoutで先にqueueを読む可能性があり、通知は同期原語ではなくヒント。既存mailbox/transaction/worker APIおよび比較envは変更しない。実task呼出・112 wait plannerは未接続。

## 検証
g++ C++11 -O2 -Wall -Wextra -Werror とASan/UBSanでworker新規試験を各202条件・10302 step（0..100回ACK失敗×通知成否）実行、PASS。既存pumpの同じ処理コードを手動転記し、wake bitの最小ヘッダとfake mailboxを使った局所ホスト試験。実リポジトリ全ヘッダとのビルドはCI待ち。ACK成功時だけ1通知、画像処理は1回、通知失敗後もidleでACK再送なし。既存capture回帰1313条件に通知の順序・成功/失敗検査を追加（新規実行未確認）。成功101条件で通知成否を交互に注入、他の1212条件では通知しない設計。

## 資源・限界
追加永続RAM 0B、画像バッファ0B、浮動小数演算0、成功時のみ通知。30Hz request+ACKなら60通知/s、仮に1000 cycles/通知なら全体0.0125%（240MHz×2）/片core0.025%。これは既存111の通知予算の内訳で二重加算しない。実stack/CPU/起床遅延/精度、実RTOS、同時タスク、通知失敗時の有限待機からの復旧は未測定。通知を先行してもowner状態に触れないという既存契約は維持。

## 次
実owner/worker loopにadapterと112有限待機を接続、ACK retry絶対時刻・期限優先・連続通知下の他task余力を検証する。gate統合・取得timeout/flush、遅延姿勢高周期予測、長時間3D評価へ。
