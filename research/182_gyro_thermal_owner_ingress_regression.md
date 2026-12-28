# 182: 実thermal ingress/FIFO/stop ACKのowner寿命回帰

2026-12-29 JST。開始main 387e9e015846fcdd7c5d448fad4c04317f5b4643。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗、#181、実ingress/history/FIFO/retained slotとsnapshot依存を確認。今回は小さな実型統合回帰を優先し、既存header、本番、CI、基本方針は変更しない。

## 問いと実装
新ownerのepoch/seq/nonce/timestampが旧ownerと重複する場合、#181 envelopeを実IMU入口とstop fenceの前で照合すれば旧payloadの状態変更を阻止できるか。tests/clone_thermal_owner_lifetime_ingress_host.cppで実CloneThermalImuRecord、CloneThermalGyroHistory、CloneThermalImuIngress、CloneThermalStopFifo、ThermalStopAck、CloneThermalStopFenceを接続。旧recordとACKを現行handleでdispatchする前に棄却し、正常なrecord/ACKだけ既存の局所検査へ渡す。gapは受理したrecordの連番から判定。ID検査通過と処理成功は別。実装変更ではなく利用方法の回帰試験。

## ホスト実測
g++ -std=c++11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude tests/clone_thermal_owner_lifetime_ingress_host.cpp を実行。別ビルド -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie もPASS。4 epoch×3 nonce×3時刻×2旧broken×4旧queue深さ×2新gap=576決定論的合成条件。
- 旧recordを裸で渡す対照では576/576受理。envelope付きでは1440/1440旧recordのcallbackが0、latestとlastSeq維持。正常recordは576/576受理、欠落あり288条件はhistory.advanceがgap、なし288条件は2区間成功。
- 同一ACK fieldsを裸で渡す対照では576/576 ready。旧envelopeは576/576 callback拒否、現行ACKは576/576 ready、finish後mismatch。
- 容量4 FIFOが旧recordで満杯の144条件では現行recordのsendが失敗した。ID照合はデータ汚染対策であり可用性/退役証明ではない。試験では排出後に再送して検査したが、実producerは欠落を連番に反映する必要があり、無条件再送を推奨しない。
- SerialLockはno-op、直列のみ。実タスクの停止や生センサ、並行動作の検証ではない。

ローカルgit cloneはDNS失敗。GitHub連携で取得した4 headerをローカルに再構成しgit hash-objectで一致確認: owner_lifetime 64758c50c9bbcb13a99a7cb290474f44c2673047、imu_ingress e78ec1e1d33187622037c6c82618eca17ac2bf24、stop_fifo 522c2b89988e7947427e3da403e0ae36677b9e1f、gyro_history b4b1779d3d470f10a2abe5b8778e3d2edeabd187。試験blob 0936c6d4e10f16fb690a5e00d433f3ccea61be7c、commit 4a592466c7f7184e64714845bd19b6093f2ade40、main読み戻し一致。

## 資源と精度
PC sizeof実測: record 64→72B、ACK32→40B、16件FIFO(SerialLock)1040→1168B、増分128B。追加画像0B、動的確保0、ID比較O(1)、浮動小数点追加0。400Hz recordの8B増分は片方向3.2kB/s、enqueue/dequeueで計6.4kB/sの論理コピー増分（実バス転送ではない）。ID検査100cycle/recordと仮定すると40000cycle/s、240MHz×2の0.00833%、片core0.01667%。実際のcycle、lock、ACK頻度、stack、target ABI未測定。旧packetによる排出時間も別。4件を200Hzで1件/回drainと仮定すれば20ms分の処理機会を消費。角度精度向上を測定していない。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core、2026-12-29確認)
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html (SMPの排他には片core割込禁止だけでは不十分、2026-12-29確認)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/387e9e015846fcdd7c5d448fad4c04317f5b4643/include (既存実装固定)
外部ソース転載なし。SDKソースcommit未固定。

## 次
実snapshot/prediction型の#181 real modeビルドとretained slotへの寿命preflight、独立gap通知・completion経路、旧queueを残さない退役/再開契約を検証。161回帰、168 coalescing、実RTOS、CI、ESP32-S3ビルド、実nominal kernel、実機未検証。旧タスクが新handleで再stampできないよう生成時にhandleを固定し、旧タスクの停止証明を別途行う。
