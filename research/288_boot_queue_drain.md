# 288 owner直列化の入力batch・queue drain・観測鮮度
2027-01-02 JST / V8合成モデル / 採用保留

## 問い
main cb42b014dd0c4904f24ab90e5fc0542ebb3fc39d の方針4ファイル、索引、#287、実owner/mailboxと前回試験を確認。#287は公開完了後のイベント処理時間、既存backlog、FIFO一括配送を除外した。容量を増やせば1kHz姿勢推定の鮮度も回復するのか。

## モデル
node tests/boot_queue_drain_model.js
ジャイロ1kHz/加速度400Hzの論理イベント（BMI270の実ODR設定ではない）、独立位相100us刻み、各250組。観測時刻0より後から5000usまで。初期化によるowner占有D=0/250/500/1000us、処理時間C=50/150/300us/event、初期backlog 0/2件（観測時刻-100,-50us、投入0us）。投入は即時または500/1000/2000us周期の一括配送、奇数batchに0/200usの追加遅延。前歴からの未配送データはモデル化しない。同時到着は観測時刻順、等時刻gyro先、全到着をdispatchより先に受理。待ちqueue容量2/4/8（実行中1件を除外）、満杯で新規イベント破棄。ownerの処理は非プリエンプティブ、入力側は独立。占有開始時に実行中eventなし、終了後は連続drain。5msまで生成した全イベントの処理完了を評価。無限容量FCFSの独立漸化式と離散イベント実行のpeak/完了数/最大遅延を比較。有限容量は保存則、無損失条件、無損失時の無限容量との完全一致を検査。500usは比較用仮定（確定仕様でない）。欠測時は当該初期化を無効化する設計を想定するが、制御イベント線形化や推定器は未実装。

## 結果
36000条件、344493検査PASS（V8実行）。以下D=250us、C=150us、各250位相。最大値は無限容量、Q4の各率は全位相に対する全イベント条件の割合（実機確率ではない）。
|batch us|奇数遅延 us|初期backlog|最大待ち件数|最大観測→完了 us|最大投入→完了 us|Q4無損失%|Q4無損失かつ投入→完了<=500us %|Q4無損失かつ観測→完了<=500us %|
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|0|0|0|2|450|450|100.0|100.0|100.0|
|0|0|2|4|750|750|100.0|0.0|0.0|
|1000|0|0|2|1200|300|100.0|100.0|0.0|
|1000|0|2|2|1200|550|100.0|0.0|0.0|
|1000|200|0|2|1400|300|100.0|100.0|0.0|
|1000|200|2|2|1400|550|100.0|0.0|0.0|
|2000|0|0|3|2200|450|100.0|100.0|0.0|
|2000|0|2|3|2200|550|100.0|0.0|0.0|
|2000|200|0|3|2400|450|100.0|100.0|0.0|
|2000|200|2|3|2400|550|100.0|0.0|0.0|

容量保証と観測鮮度は別。特にbatch配送ではソフトqueueに入る前に鮮度を失う。投入時刻のみの監視では検出できない。B=2000usなら配送待ちだけで最大Bに近くなり、追加jitter/処理時間でさらに増加する。実センサの共通ODR格子、FIFOフレーム、I2C転送時間、他タスクによる中断やクロック変換は別途計測。300deg/sの一定回転なら観測年齢1msは0.3degの角変化に相当するが、予測補償後の姿勢誤差ではない。

## 資源
#281 PC slot 32Bを仮定しQ2/Q4/Q8は64/128/256B payload、管理と実行中コピー除外。C=50/150/300usをCPU busyと仮定した1,400event/sのCPU負荷は片core7/21/42%、2core正規化3.5/10.5/21%（実測でない、I2C・OS除外）。C=150usでもIMU発展目標CPU全体5%を単独で超過するので容量の増加だけでなく処理時間を削減する必要。Cは実測値でなくスイープ用。5%なら他処理を除き平均C<=71.43us/eventが必要（2core正規化）。追加画像0B。初期化D=250usを10Hzで実行する仮定の追加負荷は2core正規化0.125%。
FreeRTOSの非ブロック投入失敗を独立gap世代へ伝え、満杯の同じqueueにgap通知を積むだけの設計を避ける。制御イベント取消は次のcommit直前の独立世代検査で反映する案（未検証）。投入・観測・完了の3時計をログに保存し、平均ではなく最大/p99を計測する。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cb42b014dd0c4904f24ab90e5fc0542ebb3fc39d/research/287_boot_revision_phase_sweep.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cb42b014dd0c4904f24ab90e5fc0542ebb3fc39d/include/boot_replay_owner.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cb42b014dd0c4904f24ab90e5fc0542ebb3fc39d/include/boot_timed_mailbox.hpp
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)
- https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.PDF rev1.6 2026-03 pp34,39 (FIFO満杯方針・共通ODR格子)
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html (queue非ブロック投入)

## 次
owner prepare/commit C++統合、独立gap/取消世代の線形化、実FIFO ODR/遅延と最悪処理時間の計測。3D視覚慣性融合・カメラ特徴共用は継続。今回は#287モデルの不足を補うため合成queue試験を選択。C++統合/CI/ESP32ビルド/実機/姿勢精度未検証。本番ファーム・基本方針変更なし。
