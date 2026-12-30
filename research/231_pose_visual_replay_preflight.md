# 231: 再伝播予算の専用preflight移行比較
2026-12-31 JST / 開始main 187e2648799c5ce61f6dabe10d9d53668eb8edcd

## 問い
#228のcount-only advanceを#229/#230のpreflightへ置換して、温度/非温度履歴で採用判断と区間数・品質・棄却時live不変を維持できるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#230と#228実コード・両履歴を確認。既存#228を残し、独立host候補で同じ現在のhistory上の旧経路（advanceでcallback count）と新経路（preflight）を比較する。旧headerバイナリとの比較ではない。温度品質棄却はcoverageと分離し、strict stale/missingを拒否、permissiveは品質を返す。ゼロ長はnoneであり温度freshや視覚観測確定の証明ではない。単一owner・履歴不変を仮定し、本番は変更しない。

## ホスト試験
実headerをAPIから取得・転記しgit hash-objectで一致: plain d9e5af2c913e5ae7c543e2b4d95fe4794ed9b9e6、thermal 4d0acc247dcfe5534f0d843dc36d9ee81bbca1c2。新test 311393a02d69a401a6cb26664dfef4276730f5fa。g++ Debian 14.2.0-19 x86-64。ローカルでは3ファイルを同一dirに置いた。リポジトリからの再現:
- g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/pose_visual_replay_preflight_host.cpp -o /tmp/replay231 && /tmp/replay231
- g++ -std=c++11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/pose_visual_replay_preflight_host.cpp -o /tmp/replay231san && /tmp/replay231san

各3840条件×7群=26880条件、3経路=80640 attempt/ビルド。旧/新同一合成clockでdecision/count/steps/quality/liveが全一致。通常/ASan+UBSan両PASS。受理時の一定rateスカラー積分は解析値との差<1e-10 rad、全棄却live不変。各群にepoch、FIFO gap、old/partial/zero-length、backlog、予算、鮮度、clock逆行、callback失敗を含む。20標本入力/容量16、5ms周期、tempAge10ms、温度補正0.25rad/sまたは欠損0。真値姿勢・実際の温度変化ではない。

|群|同一cost accept|半preCost accept|非ゼロ再伝播 accept（旧/新半cost）|温度理由棄却（同一cost）|
|---|---:|---:|---:|---:|
|非温度|119|135|7/7|0|
|fresh permissive|119|135|7/7|0|
|fresh strict|119|135|7/7|0|
|stale permissive|119|135|7/7|0|
|stale strict|112|128|0/0|56|
|missing permissive|119|135|7/7|0|
|missing strict|112|128|0/0|56|
|計|819|931|35/35|112|

重要: 合成のpreCost 50/600usを半減させる感度試験で増えた112採用はすべてゼロ長のno-op。非ゼロ再伝播採用は35のまま。ゼロ長ではそもそも区間走査がないため一律半減は楽観的で、実時間の改善を表さない。ゼロ長でも同時刻の視覚補正自体は可能だが、ここでは実際の画像更新を実装していないため、acceptを視覚観測頻度に数えない。strictもzero-lengthの品質noneをfreshとして扱わない。異常条件多めの格子で実際の採用率を予測しない。

## 資源と限界
同一ownerでcount-only advanceの2走査をpreflightの1走査へ置換し、実advanceの2走査を保持。N=16で最大60→45区間訪問（25%）、姿勢kernel最大15回は不変、O(N)、追加永続RAM/画像バッファ0B（候補の既存履歴利用、stack/target ABI未測定）。100cycles/訪問・10Hz・240MHz dual-core仮定: 60000→45000cycles/s、全体CPU0.0125→0.009375%、1回6.25us相当。noop最適化や温度処理単価は不明。仮定の半preCostを実際の50%高速化と解釈しない。実測WCETなし。候補はscalarで時刻付き視覚補正、姿勢/共分散、owner確定、backlog回復、RTOS/実機未統合。合成時刻は小さい固定範囲、uint64 overflow/長時間時計未検証。最悪時間見積超過時の実CPU消費は取り消せない。#230開始commitのpush CI検索0件、#231を既存host CI loopに登録、新CI未確認。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-31確認: 240MHz dual-core、GC0308最大30fps、公称値。V1B表記と地磁気記述差は既報、実機リビジョン不明）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/187e2648799c5ce61f6dabe10d9d53668eb8edcd/tests/pose_visual_replay_budget_host.cpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/187e2648799c5ce61f6dabe10d9d53668eb8edcd/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/187e2648799c5ce61f6dabe10d9d53668eb8edcd/include/clone_thermal_gyro_history.hpp

## 次
非ゼロの再伝播を重点に実時間計測（target cycle、最大/分位・温度別・ゼロ長別、WCETは別）、IMU事前積分でkernel回数削減（3D非可換回転・バイアス・共分散を分離）、実ownerと#225/#223/#216/#217/#207統合、backlog優先時の視覚飢餓対策。既存基準は保持、基本方針変更なし。
