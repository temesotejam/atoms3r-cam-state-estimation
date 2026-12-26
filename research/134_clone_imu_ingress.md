# 134: 独立IMU acquisitionから単一ownerへの有界入口

2026-12-26 JST。開始main b49576c015b2be3879dae9e1a0b6aae0c87c9c79。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、133、実clone_gyro_history.hpp/live_output.hppを確認。133 push CI run 51896071498 は全24 job success（owner-queue-smoke含む）。実機実行ではない。

## 問い・契約
133の診断ではowner停止とgyro取得停止が同時だった。実CloneGyroHistoryはsingle owner専用、push/advanceを別coreで同時に実行してはならない。IMU producerが継続する場合、固定容量・時系列順の入口キューでownerに渡せば、処理停止中の標本を保持できるか。latest-onlyは姿勢公開mailboxには適するが積分用入力とは別。producerは実取得時刻、epoch、連続番号、gyro、欠落フラグを渡し、ownerが唯一履歴を更新。順序違反・旧epochは拒否し、欠落は次受理標本のbrokenに伝播。未知の断絶はepoch resetを検討。時刻差だけで欠落を推定しない。通知は起床ヒントでありキュー内容の代用にしない。

## 合成試験
tests/clone_imu_ingress_model.js（実行: node tests/clone_imu_ingress_model.js）。同一関数をJS実行環境で実行済み。1秒、200公開予定枠、5ms owner、200/400Hz producer、16/32履歴、35/60msの解析anchor遅延、0/12/30/60ms単一owner停止、容量1/4/8/16/32、1枠drain 2/4/8/32、drop newest/oldest、5位相(0..2ms)。6400条件、公開枠・標本収支・容量上限・有効時の連番をassert。別途2条件（1標本欠落と正常）。暖機100ms、理想等周期・queue処理時間0、sample先着同時刻、停止中producerは正常。maxAge=10ms、maxGap=7ms。実C++/OS/driverは未実行。anchorは各予定枠の35/60ms前に存在すると仮定（実融合では別途成立確認）。実姿勢の真値や推定誤差を測る試験ではない。

表は35ms anchor、200Hz:履歴16、400Hz:履歴32、drop newest、1回最大8 drain、5位相の最悪値。validは200予定枠中の有効公開数（停止中のskipも分母に含む）、復旧は停止区間末端から初回validまでの時間。

| IMU Hz | 停止ms | queue | 最大欠落 | 最小valid/200 | 最悪復旧ms |
|---:|---:|---:|---:|---:|---:|
|200|12|1|3|189|43|
|200|12|4|0|197|3|
|200|30|8|0|194|0|
|200|60|16|0|187|5|
|400|12|4|4|189|43|
|400|12|8|0|197|3|
|400|30|8|6|186|40|
|400|30|16|0|193|5|
|400|60|16|10|180|40|
|400|60|32|0|185|15|

400Hz/60ms/32 queueの最大backlogは26。容量だけ増やしても8件ずつのdrainにより復旧が遅れる。400Hz/16履歴/60ms anchorは全条件valid=0。400Hzで1標本だけ欠落すると隣接時刻差5msで7ms上限内だが、連番を使うと7公開枠をgap棄却（193/200 valid、正常200/200）。1標本欠落の物理的姿勢誤差は本試験対象外。

## 定量設計
独立入口とowner履歴は別容量。想定record: epoch uint64、seq uint64、時刻 uint64、gyro float[3]、flags、整列込み40B（ABI未確認）。8/16/32件で320/640/1280B、キュー管理・タスクスタック別。既存履歴16×24Bから32×24Bへの拡張は別途384B（設計値）。画像追加0B。400Hz、send+receive各1000 cycles仮定で800k cycles/s、240MHz×2全体0.1667%、8 receiveは片core33.3us（push/notify/I2C/OS/replay等除外）。処理時間は実測しないとdrain上限を決められない。定常drain件数/周期はproducer rate以上、backlog復旧には厳密に上回る必要がある。実装ではproducerとownerを分け、短時間のqueue操作とowner内drain、epoch/seq検査、欠落伝播を明示。60ms anchorは32件履歴が候補だが、今回は容量も本番も変更しない。

## 一次資料
- Bosch BMI270 datasheet rev1.6 (2026-03), p34, standard FIFO 2048B、headerにsensor time等、streamingは最古上書き、FIFO modeは最新棄却: https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.PDF
- Bosch API v2.71.8（release短縮SHA 126b685、導入は未実施）: https://github.com/boschsensortec/BMI270_SensorAPI/releases
- ESP-IDF v4.4.7 esp_timer 遅延callbackのskip: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html
- 実history: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b49576c015b2be3879dae9e1a0b6aae0c87c9c79/include/clone_gyro_history.hpp
- 前回CI: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51896071498

sensor FIFOと今回のsoftware queueは別。実M5Unified driverのFIFO/DRDY/時刻対応・取得周期・欠落検出方法・実機CPU/RAM・実姿勢精度は未確認。次: fixed-capacity C++ ingress contract（epoch、sequence、broken、bounded drain）を実historyへ単一ownerで接続、回帰後に独立取得診断。長時間3D融合とIMU単独比較は継続課題。基本方針・本番変更なし。
