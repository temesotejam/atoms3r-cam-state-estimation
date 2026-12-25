# 111: 通知駆動C++ adapterと公開成否の分離
2026-12-25 JST。開始main 2721e504b7396697f42cec427cf77eeaa6210ab1。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、110、platformio.ini、owner mailbox/worker pump/static queue、capture queue、owner_queue_smoke、CIを確認。110 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51730228271 。既存の比較envと基本方針を維持。

## 問いと原典
通知失敗をqueue公開失敗として扱うと、既に公開済みのrequestのrollback/再送やACK重複を誘発しうる。公開成否と通知成否を独立して表し、既存mailboxの状態遷移を変えずに通知を追加できるか。
- ESP-IDF v4.4 ESP32-S3 FreeRTOS: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （eSetBits、xTaskNotifyWait、通知pending、xTaskCreateStaticのstack depthはbytes）。2026-12-25確認。上流commit未固定、外部コードコピーなし。
- SDK header reference: https://github.com/espressif/esp-idf/blob/master/components/freertos/FreeRTOS-Kernel/include/freertos/task.h （参考、固定SDKのAPI契約はv4.4を優先）。

## 実装
clone_event_wake.hpp: capture/ACK/IMU/reset/requestのbit、公開後にのみnotifyを呼ぶ汎用adapter。invalid bitは公開前に拒否。公開済みなら通知失敗時もpublished=true; rollbackや同一payload再送の条件にnotifiedを使わない。呼出側が有限timeoutで再検査する。
clone_event_wake_freertos.hpp: task context専用、live handle、notification slot 0を専有する契約。eSetBitsで合流、waitはentry clear=0、exit clear=全bit、無限待ちを拒否。通知bitはヒント、全入力を再検査。task寿命や優先度、tick変換を自動管理しない。既存owner mailboxへの接続は次回。
owner_queue_smokeに専用静的taskでself notify（wait前通知、OR、消費、無限wait拒否時のpending保持）を追加。Arduino loop taskと通知slotを共有しない。これは実機実行用の診断コードであり、今回実行していない。

## ホスト検証
g++ C++11 -O2 -Wall -Wextra -Werror、ASan/UBSanでclone_event_wake_host.cppを実行、各1026条件PASS。256 bitパターン×4公開/通知成否、2個の高位bit異常。公開先行・無効bit/公開失敗で通知しない・通知失敗時も公開成功の保持を確認。FreeRTOS APIそのもの、並行task、実mailboxは未実行。110のJS合成モデルもCIへ追加したが今回Nodeで再実行していない。target buildと新CI未確認。

## 資源と限界
adapter自体に永続データ/画像バッファ/浮動小数演算なし。通知値は既存TCB。診断専用taskは別途4096B stack + StaticTask_t、実機sizeof未測定、本番には追加しない。capture/request/ACK各30Hz、IMU200Hzなら最大290 notify/s（reset・再送を除外）、仮に1000 cycles/notifyなら全体0.0604%、片core0.1208%（240MHz×2、通知処理のみ、実測ではない）。context switch、待機、cache、競合、実CPU負荷は未測定。姿勢精度は直接評価していない。tick待機は厳密な壁期限保証ではなく、残時間の丸めと再検査が別途必要。

## 次
owner transaction成功後のrequest通知、worker ACK公開後の通知、capture/IMU producer接続。有限timeout（ACK再送・IMU期限・horizon）のtick変換と優先順位・連続通知下の飢餓防止。実taskの起床遅延・stack/CPUを計測、取得timeout/flush、遅延姿勢の高周期予測へ。
