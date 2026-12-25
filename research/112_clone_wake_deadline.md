# 112: 絶対期限と有限tick待機のC++基準
2026-12-25 JST。開始main 1b346b751be41605487a463a56d1cf6590abd7fc。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、093/110/111、owner transport/mailbox/transaction、worker pump、通知adapter、platformio.ini、CIを確認。111 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51738150588 。既存比較envと基本方針は維持。

## 問い・一次資料
IMU期限、撮影horizon、壁期限、ACK再試行のうち最も早い絶対期限から、通知待機の有界tickを安全に計算できるか。単純な残時間切り捨ては1tick未満で0tickになり空pollを繰り返す。逆に切り上げてもtick位相とscheduler遅延があるため壁期限保証にはならない。
- ESP-IDF v4.4 ESP32-S3 FreeRTOS API: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （xTaskNotifyWait、tick単位、0tickは非待機、通知による早期復帰）。
- ESP-IDF v4.4 esp_timer: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （単調us時計、RTOS timerのtick分解能）。
- M5Stack: https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz×2、GC0308最大30fps）。2026-12-25確認、上流コミット未固定、外部コードコピーなし。

## 実装
clone_wake_deadline.hpp: 4つの任意絶対期限を最小化、UINT64_MAXは無期限sentinel。既存CloneOwnerTransportのage<=maxAge許容に合わせ、stamp+maxAge+1を最初の失効usとし、表現不能時はsentinel。期限到来済みは0tick、未来はceil(残us*tickHz/1e6)を有限capに制限。乗算前clampで64bit overflow防止、0Hz・1MHz超・0cap・UINT32_MAX capを拒否。実際のTickType_tの範囲、portMAX_DELAY、configTICK_RATE_HZは呼出側で確認すること。期限の値は単一ownerが組み立て、クロック逆行は上位で棄却。既存transport/worker/FreeRTOS adapterには未接続。
毎回のwake（通知/timeout両方）後に新しいesp_timer時計で全入力と期限を再検査し、処理済み期限を更新してから再待機する。0tickの古い期限で反復しない。連続通知でも期限を先に処理すること。期限を受理条件として再検査し、タイムアウトの起床自体を期限厳守とみなさない。高優先度task連続ready時の他task飢餓は別途上限とpriority設計が必要。1tick未満の厳密な処理期限が必要ならesp_timer通知等を比較する（これもscheduler遅延あり）。

## ホスト実行・理想位相モデル
g++ 14.2.0 C++11 -O2 -Wall -Wextra -WerrorおよびASan/UBSanでclone_wake_deadline_host.cppを実行し、各68,620条件PASS（6 tickHz×4 cap×残時間0..20ms/7us、64bit境界、期限最小化、無期限/異常入力）。別に5,000,000位相条件（残1..5000us×位相0..999us、1kHz tick・cap10、通知なし・即時scheduler・理想周期）を同じ試験で実行。起床時刻はticks*1000-phase。早期2,497,500、同時5,000、遅延2,497,500、期限差-999..+999us。確率でも実機統計でもない。capに達する場合は意図的な早期再検査、実RTOSのtick停止/遅れ/割込み/dispatch latencyはモデル外。早期timeoutではまだ期限に達していないので再待機、遅延時は期限超過結果を棄却する。
1kHz tick・残1..999usでは切り捨てが全条件0tick、今回の方式は全条件1tick。5000us IMU周期に対して理想tick位相の最大遅延999usは約20%; 100Hz tickでは1tickが10msで5ms周期に不適。実SDK設定と起床遅延を確認してから統合する。

## 資源
期限4個は32Bの値領域（永続保存不要、ホスト/実機sizeofは未測定）、追加画像0B、浮動小数演算0。最小化3比較、通常の変換で64bit整数除算2回、乗算2回と比較・加減算（コンパイラ最適化前、cap経路では少ない）。仮に290回/秒・1000cycles/計画ならデュアルコア全体0.0604%・片core0.1208%（240MHz×2、計画のみ、実測でない）。64bit除算、context switch、連続通知、実CPU・RAM・姿勢精度・実機は未測定。厳密な高周期出力をこのhelperのみで保証しない。

## 次
実owner transaction成功後のrequest通知・worker ACK成功後通知に111 adapterを接続し、112の有限待機計画で統合する。全入力確認/期限更新/連続通知の有界処理、gate統合、取得timeout/flush、遅延姿勢の高周期予測へ。
