# 114: ACK再試行の絶対期限と連続通知下の起床抑制
2026-12-25 JST。開始main 608f81329df99232e88fc89bd02f0fdc75676fd1。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、112/113、worker pump、wake worker/FreeRTOS adapter、owner transportを確認。113 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51753931234 。

## 問い・一次資料
ACK格納失敗時にすべての通知でpump.stepを再実行すると、連続通知で再試行が増える。再試行時刻のgateだけでは起床そのものは減らない。pending ACK中だけ通知に反応しない有限待機を使えるか。
- ESP-IDF v4.4 ESP32-S3 FreeRTOS API: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （xTaskNotifyWait / vTaskDelay / tick単位）。2026-12-25確認。上流コミット未固定、コードコピーなし。
- リポジトリの同一commit include/clone_worker_pump.hpp, include/clone_owner_transport.hpp: pending中はACKのみ再送、reset/expireでも旧ACKまで次要求を発行しない。よってpending中の新規request通知は仕事を増やさない。ただし停止・異常復旧を待たせることは別途評価する。
通知待機は連続通知で直ちに戻り得るため、再試行gateと実際のBlocked時間の確保は別問題。単なるtaskYIELDでは低優先度taskの実行を保証しない。

## 合成モデルと結果
tests/clone_ack_retry_schedule.js をJS実行しPASS。時刻0で画像処理済みACKの初回格納を試行、格納先は0..10000us（100us刻み）で空き以降空き続ける。通知間隔100/200/500/1000/2000us、100us刻み全位相、通常timeout 1000us、retry間隔500/1000/2000/5000us。各間隔3838条件、合計15352条件×3方式=46056スケジュール。時刻100us刻み、処理時間0、通知やdeadlineと同時に即時起床、scheduler/RTOS tick遅延なし。単一ACK、停止なし。モデルの画像処理回数カウンタは1のみ。実C++や実キューの試験ではない。
方式: base=通知/timeout毎に試行、gate=通知/timeout/期限で起床するが期限まで試行せず、block=pending中は次回retry期限でのみ起床。最初の失敗後は実装時に試行完了時刻から正の間隔を加算し、期限前の再試行禁止。tick位相で早起きしたら再待機、遅延したら絶対時刻から1回だけ試行、catch-up連打禁止。
| retry us | base試行合計 | gate試行合計 | gate起床合計 | block起床/試行合計 | 空き以降最大遅れus |
|---:|---:|---:|---:|---:|---:|
| 500 | 47238 | 43738 | 64738 | 43738 | 400 |
| 1000 | 47238 | 24738 | 49488 | 24738 | 900 |
| 2000 | 47238 | 15238 | 53638 | 15238 | 1900 |
| 5000 | 47238 | 9538 | 66088 | 9538 | 4900 |
100us間隔通知、10ms後にslot解放、retry2msの例: base101試行/101起床、gate6試行/101起床、block6試行/6起床。gateだけでは高優先度workerがreadyを繰り返し得る。blockは既存single-flight契約が前提。ACKの格納成功直後にpendingを解除し通知、owner受信までの遅延は別。
連続失敗時のretry試行率は理想的に500/1000/2000/5000usで最大2000/1000/500/200回毎秒（初回除外）。2ms例の削減率94.06%は合成条件のみ。仮に起床+処理1回1000cycles、240MHz×2で10000回/sから500回/sなら全体約1.9792%削減（仮定、RTOS/実処理時間未測定、平常時ではない）。追加画像0B、retry期限値8B、浮動小数演算0の設計候補。2msは比較候補で確定しない。実1kHz tickでは112の±999us理想位相とscheduler遅延が加わり得る。停止要求の遅延、ACK解放位相、期限超過での観測棄却、owner drainingの時間、他task deadlineを計測すべき。

## 次
実C++ timed worker adapterに既存pump/wake/112 wait plannerを接続し、pending時は有限の通知非依存待機（vTaskDelay等）と時刻再確認を比較する。停止/リセット契約、無限再送での診断、通知残留、実際のRTOS遅延を検証する。ownerの期限優先処理、gate/driver統合、遅延姿勢高周期予測、長時間3D評価も継続。実機、姿勢精度、CPU/RAM、C++統合未検証。基本方針、既存ファームウェア・CIは変更しない。
