# 183: owner再構築前の有界FIFO排出と再開時容量

2026-12-29 JST。開始main 8c73cf78f18eb072284f8b546677cfd219507da3。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#124/130/164/180/182、実寿命envelope・FIFO・保持slot・quality latch・snapshot型を確認。今回は#182の容量占有反例に対して、姿勢型の統合より先に再開時の容量回復を小規模に検証した。本番・既存header・基本方針・CI無変更。

## 問いと契約
寿命IDにより旧payloadを棄却しても、FIFOへの送信そのものは拒否されない。空の確認後に旧producerの最終送信が走る可能性がある。実CloneThermalStopFifoはsend/receive/emptyを独立lockで保護し、clear APIを提供しない。既存#163/164のstop ACK/末尾検査を維持し、旧送信元が今後一切queueに触れないことを別途証明した後、旧ownerが必要な末尾記録を回収し、有界排出・空確認を完了してから新producerを開始する。単なるtimeout/empty/ID照合では開始しない。末尾欠落があれば姿勢の連続性は不明、明示gap/再初期化へ。再利用には全task/reader/外部送信元の退役も別途必要。今回の破棄試験は旧ownerを廃棄する経路の容量だけを評価し、連続姿勢を引き継ぐ経路で必要なIMU標本を捨てることを推奨しない。

## PCホスト実行
tests/clone_thermal_owner_queue_restart_host.cpp。g++ Debian 14.2.0-19、C++11 -O2 -Wall -Wextra -Werror -pedantic と、-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie の両方PASS。実owner_lifetime/FIFO headerをconnectorからPCに転記しgit hash-objectで元blob一致（64758c50c9bbcb13a99a7cb290474f44c2673047、522c2b89988e7947427e3da403e0ae36677b9e1f）。Recordは64BのABI fixtureで実IMU型ではない。SerialLockはno-op。producer parkは外部が保証したと仮定し、実停止ACK/RTOS/並行処理を証明する試験ではない。

容量1/4/16、初期depth 0..capacity、最後の旧send有無、1/2/4/8件の排出予算、timeout印0/1/3回目、計576合成条件。全条件でpark後排出完了、再開後は最大容量まで新IDで送信成功し順序も一致。旧packet計3780個排出、最終旧send満杯失敗36回、timeout時点で非空354条件（条件ごとの診断印であり実時間deadline試験ではない）。空確認を先に行いpark前の遅延旧sendを追加する24対照条件すべてで、新producerの無排出burst容量が1件減る。これは合成burstであり通常400Hz入力の欠落率ではない。
試験blob d6b9a62c2c472627bfc3a3c40a7dc4e2eb5c3fd4、commit 95d5d6e4c24a94db781e6158bbb85eee4f94a3e3、mainから読み戻し内容・ローカルhash一致。

## 資源と遅延（設計試算）
PC sizeof fixture64B、packet72B、16件FIFO1168B、追加永続RAM/画像バッファ0B（既存FIFOを再利用する案、実装増分なし）。一時packet72Bとlock/stack別。park後は排出回数最大N、1回の予算Bなら最大ceil(N/B)回のdrain枠。N=16、200Hz owner枠(5ms)の場合 B=1/2/4/8で16/8/4/2枠、parkからの最大待ちを各枠5msと仮定した理想的な保守見積80/40/20/10ms（スケジューリング遅延、停止証明、再初期化を除外）。最大コピー16×72=1152B、receive1回1000cycleと仮定すると16000cycle=66.7usの片core実行時間相当（240MHz）、B=4なら1枠4回で16.7us相当。empty/失敗receive/照合/lock待ちは別。CPU実測ではない。通常経路に追加処理不要。Bを増やすと排出枠は減るが1枠の占有上限は増える。他appの期限を優先し実測でBを選ぶ。停止中の未観測回転が100deg/sで20ms続く場合は2degの回転に相当するが姿勢誤差の保証ではない。姿勢精度・実効周期未測定。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、2026-12-29確認）
- https://docs.espressif.com/projects/esp-idf/en/v5.0.1/esp32s3/api-guides/freertos-smp.html （他core実行中taskの削除を避け、状態既知の停止を使う指針。現行固定SDKとは版が異なる、2026-12-29確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8c73cf78f18eb072284f8b546677cfd219507da3/include/clone_thermal_stop_fifo.hpp
外部コード転載なし、上流SDKコミット未固定。

## 次
実snapshot/prediction型の#181 real modeビルド・実retained slotへの旧gap/completion前置照合を優先する。今回park/timeoutは直列fixtureであり、実FreeRTOS停止・再開・全退役証明、実IMU連続性、161回帰、CI/ESP32-S3ビルド・実機未検証。ローカルgit直接接続はDNS失敗、connector取得・更新で代替。
