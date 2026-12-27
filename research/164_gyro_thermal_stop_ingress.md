# 164: 実thermal FIFO/ingress/history接続と再開gap反例

2026-12-27 JST。開始main 5188d7da5899b2f3cb9e70fa1271d8bcc4e90202。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、163の本文、161のowner test/header、162/163の実headerを確認。基本方針・本番・CIは変更しない。

## 問い
163の独立fixtureを162の実thermal ingressと実historyに置換すると、FIFO満杯・入力拒否・中間欠落・停止直後の再開gapが正しく伝わるか。stop readyを姿勢妥当性と混同しないことが目的。

## PCで実行した回帰
tests/clone_thermal_stop_ingress_host.cpp は既存3ヘッダをそのままinclude。C++11 g++ Debian 14.2.0-19、通常 -O2 -Wall -Wextra -Werror -pthread と -O1 -g -Wall -Wextra -Werror -pthread -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie の両方で同一集計PASS。ローカルgit接続はDNS失敗、connector原文をPCへ転記しgit hash-objectで3ヘッダの一致を確認:
- clone_thermal_gyro_history.hpp bf2dd43490b8b2bb87197abebb15993d442896f8
- clone_thermal_imu_ingress.hpp e78ec1e1d33187622037c6c82618eca17ac2bf24
- clone_thermal_stop_fifo.hpp 522c2b89988e7947427e3da403e0ae36677b9e1f
- test e0911533da0bfcf61de4fb891efb9347909b3968（GitHub書込後再取得一致、commit 7f1c97080be0add0d181c9e8216d941cde349f26）

4件FIFO（満杯を意図的に励起）、3周期200/400/1000Hz、3 drain cadence（1/3/8試行ごと、最終drainはACK後）、8件の全256欠落mask、4番目温度時刻不正の有無、計4608条件。実rebase seedから開始し、受理した各区間でbrokenと積分callbackの有無を照合。
- ready 1920、tail_missing 2688。readyのうち中間または先頭gapを含む1914。これは網羅用条件の集計であり実運転頻度ではない。
- 満杯拒否840回、不正入力拒否1152回、受理区間16440回。異nonce/queue残存/末尾時刻不一致も照合。
- readyは末尾が揃いproducerがparkしたとする契約上の判定であって、履歴全区間の完全性ではない。試験は単一threadの決定的scheduleで実ACK通信・park・timeoutの検証ではない。
- 再開試験120条件: 周期3種×追加停止1..20ms×brokenの有無。新epochのseq=1が正常でも停止区間を補間できると誤認する場合がある。maxGap=20msの設定ではbrokenなし60条件中51が積分受理、明示brokenあり60条件全てgapとして拒否。次の連続区間は局所的に正常になるが、以前の姿勢誤差が回復したことにはならない。合成一定角速度/既知温度の試験であり実機角度精度は未測定。

## 設計上の判断と資源
停止ACKのreadyと姿勢valid/累積品質を別に扱う。未観測期間を含む最初の標本はbrokenにし、旧姿勢の正常公開を停止し、連続性を証明できるセンサFIFO replayまたは観測可能な再初期化・再整列等の明示的な復旧方針を必要とする。単なる新世代の正常標本・温度鮮度・次区間の成功では復旧扱いしない。6D状態のYaw/位置まで再観測できるとは限らない。今回は回帰だけで本番の再開処理・公開品質latchを実装していない。
PC sizeof: actual record64B、4件FIFO304B、16件FIFO1072B（std::mutex込み）。既存モジュールを接続した試験であり追加本番RAM/CPU/画像バッファは0。16件の標本領域1024B、400Hzでsend/receiveの論理payloadコピー計51200B/s（64×2×400）、既存FIFOの負荷で追加ではない。各コピー込み操作1000cyclesという仮定なら2core合計0.167%/片core0.3333%（240MHz/core、待機/OS/driver/history除外）。実測CPUではない。100deg/sの未観測回転が5/20ms続くなら回転量0.5/2deg、真の運動未知なら誤差保証ではない。

## 一次資料
- M5Stack公式仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM （ESP32-S3 240MHz dual core、BMI270、GC0308）
- ESP-IDF v4.4 ESP32-S3 FreeRTOS https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （task context queue copy/zero wait。今回のstd::mutex試験は実RTOS APIの動作検証ではない）
- 既存コード固定参照 https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/5188d7da5899b2f3cb9e70fa1271d8bcc4e90202/include

## 残課題
161のC++回帰はtest/headerを読んだが全依存の転記・ビルドは今回未実施。実FreeRTOSのstop ACKとpark/timeout、再開時brokenと公開品質のsticky管理、161 owner回帰、同時欠測、実nominal kernel比較、CI/target build。実機未接続。
