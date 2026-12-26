# 129: live replay CI修復候補と別core snapshotの鮮度契約

2026-12-26 JST。開始main c4e17756f124f7e08c1f384c5f28463a5d6eb3e7。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、128、live output/gyro履歴/atomic propagation/既存spinlockを確認。

## CIの失敗と修復候補
128のCI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51863217723 は23/24成功、hostのみfailure (job 160342817216、exit 134、invalid helper line 28のstatus assertion)。ログは失敗した呼出位置までは示さない。source監査では最後のfixtureでanchorが最新gyroより1us先のため advance(start,end) は end<start により H::time を返し、fixtureの H::wait と確実に不一致。これをlive outputで明示的に H::wait として返し、次のgyroが到着した場合の回復fixtureと失敗時の期待/実statusログを追加。未来外挿なし、異常時は無効値。新CIが成功するまで他の失敗がないとは断定しない。修正コミット21915b99b95ddfdbeb64467a06e0ad5279eac727、試験拡張1584a7aed419b6d33d9f915a46bbe4af79426823。後者のCI 51869330335は確認時queued。ローカルgitはDNS解決不可、実C++未実行。

## 問い: producerが停止しても古いvalidが制御入力にならないか
ownerの整合anchor/bias/clock/historyからローカルでreplayし、成功/失敗両方を固定長snapshotとして公開する。reader側はロック中に全snapshotをコピーし、unlock後に単調時計のnowを採取してsampleUsからageを再計算する。producerが停止・高負荷で遅延しても、最後のvalidや公開時ageUsだけを信用しない。now<sampleUs、maxAge=0、age>maxAge、既知の期待epochと不一致は不採用。epochが不明なら最新コピーのepochを利用側に明示し、別の世代との状態合成を避ける。resetとreadが競合する場合、ロックが保証するのはコピー時点の整合性であり、unlock後の同時resetに対する永久的なvalid保証ではない。強いreset同期が必要な制御側は別のepoch/利用権契約を持つ。invalid snapshotも必ず公開。readerに内部履歴への参照を渡さない。姿勢の補間/再積分/時刻API/通知はlock外。単純なvolatileやatomic indexだけの2-bufferはwriterが追い越せばコピーの競合を防げない。

## 合成試験
tests/clone_live_snapshot_model.js をV8で実行。6論理field（epoch、revision、anchor、sample、姿勢の代表値、valid）を1回ずつ順番に更新するwriterとreaderの全順序924通りを3種類の遷移で列挙。非排他コピーは2772順序中1700で旧/新どちらでもない混合値（revision 464、invalid 660、epoch 576）。排他モデルの直列2順序×3遷移は混合0。208鮮度条件で期限境界・未来時刻・epoch mismatch・invalidを確認。期限を超えた150条件すべてで公開時validのみを見る方式は誤採用、reader再判定で棄却。これは合成論理モデルで、確率・実機・C++メモリモデルの証明ではない。新C++ mailboxやRTOS実装はまだ追加していない。

## 資源の設計試算
64B snapshot 1個+独立spinlock（ABI/sizeof未確認）、reader局所コピー64B、追加画像/履歴/タスク0。200Hz公開、200Hzまたは1kHz読取で、32bit word換算16個のコピー/区間、400または1200区間/s、コピーpayload 25.6または76.8 kB/s（load/storeの合計バス量ではない）。1区間1000 cycles仮定で240MHz dual core全体0.0833%または0.25%、片core換算0.1667%または0.5%。競合、ISR遅延、OS、replayは除外。平均負荷と最悪ロック待ち時間を別に実測する。数学的姿勢精度を変える方式ではないが、期限棄却時の利用可能率を測定する。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/freertos-smp.html#critical-sections （SMPのspinlock、短いcritical section、RTOS API禁止）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c4e17756f124f7e08c1f384c5f28463a5d6eb3e7/include/clone_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c4e17756f124f7e08c1f384c5f28463a5d6eb3e7/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c4e17756f124f7e08c1f384c5f28463a5d6eb3e7/include/clone_capture_tag_freertos.hpp

## 次
修復CI確認を最優先。固定容量C++ snapshot mailboxと既存spinlock adapter、実thread試験、読取時のage/epoch検査を実装し、実owner loopに接続する。200Hz出力、16標本履歴不足率、期限達成率、長時間3D評価へ進む。基本方針・本番firmware維持、実機未接続。
