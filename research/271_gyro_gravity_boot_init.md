# 271 起動時静止初期化と運用中再捕捉の分離
2027-01-01 JST / V8 FP64単軸合成 / 本番採用保留

## 問いと既存実装
開始main e45e29d20417065dc15b19cae0ac5233013c9d91。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、#270本文・試験、#011/#012を確認。#012には既に操作者の物理静止確認後のcコマンドと2秒RestWindowがあるため、同じ機能の再実装はしない。今回は後続のNISフィルタに対する起動時誤初期化・共分散・許可情報の意味を比較する。#270の運用中救済は全腕で無効。

## 方法
512共通seed/腕、真値一定、傾斜sd=.06rad、試行内一定の角度方向系統誤差sd=.2deg、起動2秒/100Hz、XZ平面の単位比力方向に独立Cartesian .004g雑音、gyro .001rad/s雑音（起動中のbias推定は今回の対象外）。Welfordで平均と分散和、各norm±.1g、分散和平方根<=.02g、gyro最大<=3deg/s。#012の完全な実装ではなく同期単軸代理。cleanは起動・運用とも無外乱、clearsは起動中だけ等ノルム5deg外乱、persistentは両方に同外乱。起動後4秒/200Hz、10Hz角度観測、R=.004^2 rad²、Q=1e-6*dt、NIS閾値3.841458821、Joseph scalar。角度方向系統誤差は運用中も同一で、フィルタはそれを明示モデル化しない。Rは白色部分のみ。運用中の独立SやM vetoはない。

- hard: 初期推定0、P=.03²、NISのみ。
- auto: 起動品質検査のみで平均方向を採用、P=.004²/200。外部許可のない比較用。
- explicit: 品質検査かつ外部許可で起動時のみ平均方向を採用、同じP。
- explicit_floor: 同上、P=(.5deg)²。仮の系統誤差余裕であり実機校正値ではない。
許可信号はabsent（なし）、correct（起動外乱の有無を知る理想oracle）、always（常に許可、外乱時は偽保証）。trustedは初期化の出所を示すフラグだけで、現在姿勢の精度保証ではない。無許可でも暫定推定は継続し、通常NIS更新でtrustedへ昇格しない。

## V8実行結果
36条件×512=18432軌跡、起動3686400標本、14745600伝播、14771716 checks/回 PASS。同一関数2回のJSON完全一致。Node CLI/CI未実行。コードcommit 655461b7198792ec2076003dfd25edd2bde3db15、main再取得一致。

|条件|腕・許可|初期RMSE deg|4秒後RMSE deg|初期NEES平均|初期化出所確認数/512|
|---|---|---:|---:|---:|---:|
|clean|hard|3.327094|2.818659|3.74664|0|
|clean|explicit correct|0.209309|0.214914|166.81671|512|
|clean|explicit_floor correct|0.209309|0.215380|0.17524|512|
|clean|explicit absent|3.327094|2.818659|3.74664|0|
|clears|auto|5.021424|5.015689|96010.44314|0|
|clears|explicit_floor correct|3.327094|2.818659|3.74664|0|
|clears|explicit_floor always|5.021424|5.015689|100.85878|512（全偽保証）|
|persistent|hard|3.327094|3.946636|3.74664|0|
|persistent|explicit_floor correct|3.327094|3.946636|3.74664|0|
|persistent|explicit_floor always|5.021424|5.012730|100.85878|512（全偽保証）|

全条件で品質検査512/512通過。clearsのautoとexplicit_floor alwaysでは外乱解除後20480/20480重力観測を棄却。初期化が誤っているとNIS gateが正常重力の回復を妨げる。persistentではexplicit_floor alwaysの汚染採用19450/20480、hardは6938/20480。正しい外部許可は誤初期化を避けるが、通常更新の汚染や未初期化誤差までは解決しない。4秒後RMSE低減はcleanのみ92.36%。初期NEESは単軸期待1だがPが白色平均のみなら系統誤差に対して過信。0.5deg floorはこの合成分布では保守的すぎる（NEES .175）。採用値は未決定。

## 理論と設計案
真の重力方向を(0,1)、見かけを(sinδ,cosδ)とした差はノルム2 sin(δ/2) g。δ=5degで0.0872388g、0.8555m/s²（g=9.80665）。二つの状態の観測列を同一にできるため、窓を長くしてもノルム・分散・gyroだけでは判別不能。これは#265/#270の知見の起動時への適用で、独立静止検出器を実証したわけではない。
初期Pの独立雑音項はσ²/N、一定方向誤差項はσ_b²。今回の設定なら合計の標準偏差は約0.20066deg、白色のみ約0.01621deg。相関・温度・校正誤差を測定して決める。
既存#012の明示操作を維持する。初期化出所（未確認/外部確認/無効）と、時刻付きの現在品質（gyro鮮度、重力観測鮮度、NIS棄却、視覚品質）を別軸で公開する。外部許可は対象区間とepochに束縛し、リセット後に再利用しない（今回のコードではepoch契約未実装）。絶対Yawは初期化しない。運用中の姿勢ジャンプやbias再校正は別の手順・外部保証が必要。既存方針と本番コード変更なし。

## 資源（理論）
#012の既存RestWindow（PC sizeof 88B）を再利用する案。追加出所enum 1B、画像バッファ0B、初期共分散の設定は起動時のみ。alignment/API・時刻・排他は別。出所の更新判定を100Hzで5 primitive、1 primitive=10cyclesと仮定すると5000cycles/s、240MHz×2の0.00104%（片core0.00208%）。新規静止検出器の処理やフィルタ演算を含まず、実機CPU/RAMは未測定。

## 原典
- OpenVINS StaticInitializer https://docs.openvins.com/classov__init_1_1StaticInitializer.html （静止仮定、一定加速度での失敗を明示）
- https://github.com/rpng/open_vins/blob/master/ov_init/src/static/StaticInitializer.cpp （公開ソース、commit未固定、参考のみ・コード流用なし）
- OpenVINS IMU model https://docs.openvins.com/propagation （比力と重力・biasの関係）
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core）
- #011/#012/#270（開始main固定）

## 次回
外部許可の区間・epoch/一回消費契約と初期化後品質フラグを既存RestWindow/AsyncTiltと照合する。初期誤差P/系統誤差モデルを分け、外乱解除後の回復・3D/1kHz/長時間・純FP32 C++、露光時計/特徴共有・レバーアーム、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合。実画像・実機・CI・target未検証。