# 227 遅延視覚補正のowner再伝播予算とIMU周期保護
2026-12-30 JST / 開始main 2be2a05a575cd6beb17d2d66d0fa351d2625f543

## 問い・既存との差分
#226ではrevision厳密一致で観測が失われる。#127は左補正恒等式・bias再伝播・履歴容量、#135はIMU ingress、#157/#179は実温度履歴のpreflight/完了時計を検証済み。今回はそれらを再実装せず、時刻付き観測が到着した際に単一ownerで再伝播する実行枠の admission を比較する。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#226/#127/#135/#157/#179を確認。姿勢・共分散kernelは変更しない。

## 合成モデル
tests/pose_visual_replay_admission_model.js をV8で実行（Node CLI、実C++、実機ではない）。200/400/1000Hz、16/32/64標本、撮影位相0/半周期、基本画像遅延10/30/60ms＋20位相、鮮度40/80ms、到着後期限1/5ms、区間単価20/80/200us、実単価1/1.5倍を直積。ownerは各IMU tickの最初100usをIMU用に予約し、次tick前100usをguardとする。再伝播見積は200us＋区間数×単価（preflight/補正/再伝播を含む仮定）、実費は固定200us＋ceil(区間数×単価×倍率)。撮影時刻を含む最古標本から最新tickまでの履歴が必要。欠落・他task・RTOS jitterなし。各試行は独立した1観測。鮮度とwall期限は両方適用し、完了時に再検査する。比較方式は既存C++そのものではない。
- immediate: 履歴があれば開始、完了時の鮮度/期限のみ確認（IMU枠を超える反例）。
- bounded: 最新tickに対して見積がguardと期限内に入る場合だけ実行し、完了時も検査。
- defer: boundedが開始不能かつ現時点で履歴があるなら次tickの1回だけ再評価。履歴上書き・増えた区間数・鮮度/期限を再計算。成立しなければ棄却。
- IMU tickを越えた実行は次IMU更新遅延の代理指標。実費超過で結果を棄却しても消費済み時間は戻らない。状態変更は完了検査後に行うという契約のみ。実機WCET保証ではない。

## 結果
全25920条件/方式、3方式計77760試行、208800 assert PASS（独立coverage算術検査を含む）。workは仮定CPU時間の合計で測定値ではない。

| 方式 | 条件 | 採用 | 実行開始 | tick越え | tick越えかつ採用 | 仮定work us |
|---|---:|---:|---:|---:|---:|---:|
| immediate | 25920 | 14138 | 22080 | 10548 | 4946 | 41826000 |
| bounded | 25920 | 8728 | 9358 | 270 | 0 | 6346500 |
| defer | 25920 | 10656 | 11450 | 340 | 0 | 8693000 |

| 条件（実費=見積） | 方式 | 条件 | 採用 | 実行開始 | tick越え | tick越え採用 | work us |
|---|---|---:|---:|---:|---:|---:|---:|
| 200Hz cap16 factor1 | immediate | 1440 | 1040 | 1440 | 212 | 101 | 1284000 |
| 200Hz cap16 factor1 | bounded | 1440 | 917 | 917 | 0 | 0 | 541600 |
| 200Hz cap16 factor1 | defer | 1440 | 1013 | 1013 | 0 | 0 | 657400 |
| 200Hz cap16 factor1.5 | immediate | 1440 | 998 | 1440 | 316 | 151 | 1782000 |
| 200Hz cap16 factor1.5 | bounded | 1440 | 827 | 917 | 28 | 0 | 720700 |
| 200Hz cap16 factor1.5 | defer | 1440 | 913 | 1013 | 28 | 0 | 884800 |
| 400Hz cap16 factor1 | immediate | 1440 | 778 | 960 | 360 | 244 | 984000 |
| 400Hz cap16 factor1 | bounded | 1440 | 506 | 506 | 0 | 0 | 291760 |
| 400Hz cap16 factor1 | defer | 1440 | 654 | 654 | 0 | 0 | 414240 |
| 400Hz cap32 factor1 | immediate | 1440 | 927 | 1440 | 692 | 326 | 2244000 |
| 400Hz cap32 factor1 | bounded | 1440 | 567 | 567 | 0 | 0 | 341000 |
| 400Hz cap32 factor1 | defer | 1440 | 764 | 764 | 0 | 0 | 550920 |
| 1000Hz cap64 factor1 | immediate | 1440 | 684 | 1440 | 1300 | 544 | 5124000 |
| 1000Hz cap64 factor1 | bounded | 1440 | 100 | 100 | 0 | 0 | 45600 |
| 1000Hz cap64 factor1 | defer | 1440 | 172 | 172 | 0 | 0 | 75840 |

deferの実行時刻は最大1tick遅くなる。見積正確ならbounded/deferともtick越え0。見積過小時は完了再検査によってtick越えした結果の採用を拒否するが、IMUの遅延自体は防げない。したがってハードな期限保証には実測上限・分割可能kernel・優先順位等が別途必要。deferが有利かは履歴長・期限・実費で変化するため固定で採用しない。

## 資源と精度
既存温度historyはPC ABI 784B/16標本（48B/標本＋16B管理、#157）。同じ配置を仮定する32/64標本は1552/3088B（+768/+2304B）、実target ABIは未測定。画像追加0B。候補メタデータはready/期限/epoch/seq各64bit＋次回tick 64bit=40B理論（観測payload・整列別）。区間数を算術推定できる均一周期モデルではadmission O(1)、実historyのgap/可変間隔確認はO(N)。200Hz/16標本なら最大15区間、単価20/80/200usのとき最大500/1400/3200us、10Hzで常時最大実行なら2core全体0.25/0.70/1.60%（仮定、画像処理・OS・通信除外）。400Hz/32標本、単価80usなら2680usとなり2.5ms周期に収まらない。履歴容量だけ拡大しても期限達成は保証されない。精度は未評価。採用数は精度ではなく有効観測機会の代理。絶対Yawの可観測性やbias精度を保証しない。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-30確認、240MHz dual core、最大30fps公称。新旧SKUで地磁気記述差あり、実revision未確認）
- https://arxiv.org/abs/1512.02363 / https://doi.org/10.1109/TRO.2016.2597321 （Forster et al. SO(3) preintegrationとbias補正。今回の予算数値の出典ではない）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2be2a05a575cd6beb17d2d66d0fa351d2625f543/research/127_clone_live_output_replay.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2be2a05a575cd6beb17d2d66d0fa351d2625f543/research/157_gyro_thermal_history_cpp.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2be2a05a575cd6beb17d2d66d0fa351d2625f543/research/179_gyro_thermal_timed_pose_regression.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2be2a05a575cd6beb17d2d66d0fa351d2625f543/research/226_pose_visual_owner_commit.md

## 次
実historyで区間数preflightと完了時計を結ぶC++候補、IMU ingressのbacklog・実測WCET・可変周期/gap・epoch変更時の延期取り消し。#225/#223一意予算、#216予約/#217carry/#207 telemetryとの統合。今回は本番/基本方針/CIを変更しない。実C++・RTOS・実機CPU負荷・姿勢精度未検証。
