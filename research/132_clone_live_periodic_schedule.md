# 132: 200Hz姿勢公開・1kHz読取の周期モデルと履歴容量

2026-12-26 JST。開始main 332ae6e56f6043cbbe8e94adb2d96dea97774785。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、131、実gyro history/live output/mailbox/target smoke/platformio.iniを確認。131のCI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51883011212 は全24 job success（owner-queue-smokeのtarget buildを含む、実機実行ではない）。

## 問い
200Hz公開と1kHz読取を別coreで行うとき、遅延で失った周期を全部追いかけるべきか。読取回数を姿勢更新回数と混同しないこと、履歴不足と鮮度超過を分けることが重要。既存CloneGyroHistoryは16標本固定、latestTime/advanceは2標本以上と過去anchorのcoverageを要求し、makeCloneLiveOutputは未来外挿をしない。既存診断131はburstであり周期試験ではない。

## 合成試験
node tests/clone_live_periodic_model.js。同一JS関数をホスト相当JSランタイムで実行し、32条件・32,000 reader slots（各1秒、200 publish予定/1000 read予定）でassertion PASS。IMU 200/400Hz、履歴16/32、固定anchor lag 35/60ms、stall有無、追いつき/期限skipの全組合せ。仮定: IMU delivery 250us、publish処理150us、reader位相500us、鮮度上限10ms、200msの開始時刻まで履歴は既に存在、300msから100msごとに12msのpublisher停止（9回）。readerとIMUは停止しない。anchorは処理開始時刻から固定lagだけ遡る仮想状態で、実融合器の更新時刻ではない。ロック競合、画像、センサ雑音、姿勢算術、OS、reader jitter、FIFO欠落はモデル外。履歴不足カウンタは合成coverage判定であり実C++ statusではない。

| IMU / 履歴 / lag | stall | 方式 | 公開 / skip | 同一IMU時刻の連続公開 | 有効読取 / 1000 | stale / invalid | 有効age p95 |
|---|---|---|---|---|---|---|---|
| 200Hz/16/60ms | 無 | skip | 200/0 | 0 | 1000 | 0/0 | 9.5ms |
| 200Hz/16/60ms | 有 | catchup | 200/0 | 27 | 892 | 108/0 | 9.5ms |
| 200Hz/16/60ms | 有 | skip | 182/18 | 9 | 892 | 108/0 | 9.5ms |
| 400Hz/16/60ms | 無 | skip | 200/0 | 0 | 0 | 0/1000 | — |
| 400Hz/32/60ms | 無 | skip | 200/0 | 0 | 1000 | 0/0 | 7ms |
| 400Hz/32/60ms | 有 | catchup | 200/0 | 18 | 919 | 81/0 | 7ms |
| 400Hz/32/60ms | 有 | skip | 182/18 | 0 | 919 | 81/0 | 7ms |

skipはこの条件では有効読取を減らさず公開処理を9%削減。ただし200HzのIMUではskipしても9回の同一sample時刻が残るという反例を確認。通常時でも1000回読取のうち800回は直前の有効読取と同じsample時刻。sample時刻が同じでも視覚補正revisionが変化し得るため、時刻だけを理由に公開を省略してはいけない。epoch/revision/sampleの組と実際の補正イベントで判断する。最大latenessはcatchup 12ms、skip 2ms（残した予定枠を基準。missed slotsは別計上）、遅延そのものがなくなるわけではない。

## 資源・設計
16標本の等周期coverageは200Hzで75ms、400Hzで37.5ms。32標本では155ms/77.5ms。1標本24Bを仮定すると32標本化の追加384B（target ABI未測定）。履歴32で最大31区間×200Hz=6200 replay区間/s、1区間1000 cyclesを仮定すれば2core全体1.292%、片core2.583%。preflight/scan/OS/lockは別。150usの仮定処理時間ではcatchup 200回=30ms、skip 182回=27.3msの単一core相当経過時間/秒だがCPU実測ではない。精度評価は未実施。古い有効値を制御へ渡す代わりに期限超過を無効化する設計を維持。

次のtarget周期診断では予定枠・実wake・開始・公開終了・sample・revision・epochを区別し、missed/repeated/stale/history/ageを別集計。xTaskDelayUntilは絶対tick基準だが遅延後に連続実行し得るため、skip方針を明示する。configTICK_RATE_HZを表示し、1ms/5msが正確に表せない場合は周期試験を非対応とするかesp_timer通知方式を別評価。esp_timer callbackは短い通知だけとし、処理はtask側。esp_timer_get_timeの経過時間とCPU実行時間を区別し、計測中のSerial出力を避ける。固定履歴容量は現時点で変更しない。本番ファームウェア・基本方針も変更なし。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （xTaskDelayUntilとtick）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （単調us時計、遅延callback、skip_unhandled_events）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz×2、GC0308最大30fps）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/332ae6e56f6043cbbe8e94adb2d96dea97774785/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/332ae6e56f6043cbbe8e94adb2d96dea97774785/include/clone_live_output.hpp

## 次
実FreeRTOS定周期診断を独立に追加し、missed slot、freshness、unique sample/revision、履歴不足を計測する。本番owner統合、長時間3D雑音付き比較、実機実行・CPU余力の測定は未実施。今回のモデルはCI未接続。
