# 056: 共通時間窓の並行処理ログ比較
2026-12-23 JST。開始main b32273a0ddbd6f5707e9d39de4eda41d1817ff90。README/AGENTS/PROJECT_POLICY/TINY_NN/全索引/055を確認。055 Actions run 51185030635 は21/21 jobs success（host と19 camera matrix + firmware、https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51185030635）。実機なし。

## 問いと原典
独立した各タスクの集計から、同一10秒間の姿勢・カメラ・模擬制御の処理能力差を、見かけ上の精度を作らず比較できるか。054は窓の上下界のモデルのみ。今回は開始mainの src/main.cpp、src/control_probe.cpp、include/control_probe_window.hpp、src/camera_diagnostic.cpp、src/diagnostic_log.cpp、include/diagnostic_log_record.hpp の実ログ形式を監査した。
- ESP-IDF v4.4.7: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html — bootからのus時計。deep sleep後はリセットされ、ログのUSB到着時刻ではない。
- M5Stack: https://docs.m5stack.com/en/core/AtomS3R-CAM — 240MHz×2 core、8MB PSRAM、GC0308最大30fps（実効FPSとは異なる）。
- 実装根拠の固定commit: https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/b32273a0ddbd6f5707e9d39de4eda41d1817ff90

## 新規ホスト解析器
tests/parallel_log_analysis.js は単一bootのテキストを2ファイル読み込む。manual比較envとimage-probe env。操作: cで静止校正、asyncとカメラ動作を確認、p一度。全タスクの窓が制御終了を越えるまでログを継続し、さらにlogger行を受け取る。再試験は再起動。実ログや個人を含む画像をcommitしない。
```
node tests/parallel_log_analysis.js --self-test
node tests/parallel_log_analysis.js baseline.log image.log
```
ctrl_probe_final の first_us と slots×1000us で対象窓を定義。request/start/final、10000slot、ontime+miss+skip=slots、chunks範囲、stop=0を照合。8種の独立カウンタ（baselineは7種）について、重複・逆順・欠落、数値異常、mode変化、image pollの内訳、loggerの累積drop/format/short writeを検査。不完全なら比較を出さずエラー。対象窓の最後の必須行より後のlogger行を要求。これはロガー側の既知欠落検出であり、USBホスト側の全欠落やreboot、全startup異常、個別イベント境界を証明できない。単一bootの確認、定常状態、同じ入力運動/照明等は操作者の責務。保守的に対象前のlogger lossも棄却する。
各ソース内で [start,end) の名目集計窓を用い、内包窓のcount和を下界、交差窓のcount和を上界とする。計数された個々のイベントの時刻は未記録。実際は終了時刻取得の直前/同一tickに数えたイベントがあり得るので、この範囲は名目窓への帰属であって物理的な境界usでの厳密なイベント集合ではない。特に完全整列時の境界を厳密に保証するにはイベント時刻または共通カウンタsnapshotが必要。部分窓を比例配分しない。A,Bの差は [B.lo-A.hi, B.hi-A.lo]。差の符号が確定しなければ改善・悪化を結論しない。map candidateにはexpiredを含む。pub_skippedとcontrol skipは別物。image on_time/scansは予定周期達成率ではない。

## 定量結果（合成のみ）
1秒ごと10件、10秒間の対象で位相0なら名目100件、非整列なら90〜110件。9〜11Hz相当。同じ合成10Hzの独立2試験の差は -20〜+20件、つまり -2〜+2Hz。200HzのIMUでは1800〜2200件、2試験差 -400〜+400件（同じ仮定）。1kHz制御は専用窓で10000slot中9980期限内=99.8%（合成fixture）。実測でない。小さな画像FPS低下を独立1秒窓だけで断定できない。共通start/stop snapshotまたは短い窓の比較を次の改善候補とする。
解析はホスト側のみ。行数Nに対し線形走査・O(N)保持、ファームの追加CPU/RAM/画像バッファ/通信量=0（コード変更なし）。既存ログキューはdepth8×LogRecord(768B payload+len、実際のsizeofは別)であり、同時ログ発生は8件を超え得る。zero-dropを実機保証しない。wall timeはpreemptionを含みCPU占有率に変換しない。精度の真値比較は別試験。ホスト側の実行時間・RAMは未計測。

## 検証と次
同じJS関数をホストJSランタイムで実行: 1000位相×3 assertions + 差1 + 異常12 = 3013 PASS。Node CLI/実ログは未検証、CIにself-test追加。firmware・基本方針変更なし。次は新CI確認、共通窓の曖昧性を減らす診断の設計、またはIMU事前二重利用を防ぐ融合設計（視覚尤度情報の分離、退化時の特異情報、時刻相関）。実機未接続。
