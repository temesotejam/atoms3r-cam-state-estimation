# 171: 同時刻の温度補正済み端点角速度と外挿snapshot契約

2026-12-28 JST。開始main 35c5119a7a598921effaf79fe19237ce5fb007fe。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、161/168/170、実thermal gyro history/live output/quality latch/mailbox/pose extrapolationを確認。既存実装・方針・CIは変更しない。

## 問いと実コード監査
170の外挿は姿勢時刻と補正済みbody rate時刻の一致を要求する。実CloneThermalGyroHistory::walk は区間のraw線形補間平均から左端の温度biasを減算する。live outputのcallbackはその区間rateから残差biasを引く。これは区間積分用であり、最終callbackのomegaをendの角速度と再刻印してはいけない。温度観測がendに更新された場合も前区間は左端保持のまま、外挿にはendで有効な温度補正が必要。ゼロ長replayにはcallbackがない。再基準化で残差biasが変化した場合も最新revisionの整合が必要。

候補はsingle-ownerでlatest raw gyro・同標本thermal bias・その姿勢と一致する残差biasを読み、(raw - thermal) - residualを一度だけ計算する。qとrateは同じepoch/revision/generation/sampleUsで検証し、immutable valueとして一括publish。rateUsを独立検査してからsampleUsに統合してよい。既存historyのprivate recordへのO(1) accessorが必要であり、現行公開APIからinterval平均を流用しない。最新標本と姿勢の時刻が異なるなら外挿用payloadを作らない。canonical履歴へ予測値を書き戻さない。初期姿勢品質と端点temperature freshnessは別判定。strict候補では累積stale/missing、broken、部分軸、期限超過を拒否する。端点温度がsample時点でfreshでもtarget時点では期限切れになり得るため両方を検査する。noneは独立anchor由来を許すが端点温度の欠測を許す意味ではない。世代失効後に旧copyを利用する競合はこの局所モデルでは未解決。SMPでは同一spinlockでコピーする短いcritical sectionを候補とし、外挿演算やログはlock外、利用時の再照合と外部制御commitは別途設計する。

## 単軸合成実験
tests/clone_thermal_endpoint_rate_model.js のexperimentをV8で実行。Node CLI未実行。deg/s, deg, us単位。200/400Hz、外挿age 2.5/5/7.5/10ms、端点rate -300/0/300deg/s、角加速度 -10000/-2000/0/2000/10000deg/s^2、端点bias段差 -20/0/20deg/s、残差bias -3/0/3deg/s。端点のrawとbiasに同じ人工段差を置く。初期姿勢は真値、biasは完全既知、真運動は一定角加速度。区間積分そのものの段差誤差は評価対象外。前区間平均、端点raw+古い温度補正、同時刻端点補正を比較する。1080運動条件、11520 gate条件、18003 assertions PASS。gateは8採用、11512拒否。均等な人工条件であり実機採用率を意味しない。

| age ms | 区間平均RMSE deg | 古い温度補正RMSE deg | 同時刻端点RMSE deg | 端点最大 deg |
|---:|---:|---:|---:|---:|
|2.5|0.055293|0.045529|0.020156|0.03125|
|5|0.148254|0.114746|0.080623|0.125|
|7.5|0.280541|0.218875|0.181401|0.28125|
|10|0.452677|0.361478|0.322490|0.5|
|全条件|0.277784|0.220121|0.189613|0.5|

全条件最大は順に0.85/0.70/0.50deg。単軸一定角加速度aと温度bias段差db、前区間Tにおいて区間平均と端点の差は -aT/2+db/2。誤差上界への追加は (|a|T/2+|db|/2)*h、古い補正では|db|*h。端点でも0.5|a|h^2は残る。例: A=10000deg/s^2、許容0.25deg、他誤差0の理想条件ならh<=7.071ms。7.5msを無条件に外挿できない。170のL1近似項・rate誤差・時刻誤差・初期姿勢誤差は別であり、本実験は170の合成分布や予算ゲートを再現しない。温度段差やaの範囲は試験仮定でありセンサの実物理特性ではない。

## 資源見積り
endpoint accessorはring末尾参照と3軸各2減算（6減算）、有限値/時刻/品質検査、O(1)。snapshotは4個のu64 epoch/revision/generation/sampleUs=32B、thermal observed=8B、q=16B、rate=12B、軸・品質=2B、合計70B、8B alignmentなら72B、独立rateUsを残すなら80B（型配置の概算でsizeof未測定）。既存slot置換時の純増は実layoutによる。1 writer 400Hz + 1 reader 1kHzなら72B×1400=100800B/sの論理payload copy（読み書きのバス量やローカルcopyは別）。1 copy+照合を仮に300 cycles/operationとすると420000 cycles/s、240MHz片core0.175%、2core全体0.0875%。lock待ち・割込・外挿本体・他readerは除外。実測ではない。追加画像bufferなし、動的確保不要の候補。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-28再確認、240MHz dual core）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （SMP排他）
- https://arxiv.org/abs/1711.02508 （Solà、body角速度での姿勢積分）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/35c5119a7a598921effaf79fe19237ce5fb007fe/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/35c5119a7a598921effaf79fe19237ce5fb007fe/include/clone_pose_extrapolation.hpp

次: 実history末尾accessorとimmutable snapshotのC++候補、zero-length/rebase/新温度境界の回帰、161 C++回帰、失効・旧copy競合、target cycle測定。実機未接続、C++/CI/ESP32ビルド未実施、候補未採用。
