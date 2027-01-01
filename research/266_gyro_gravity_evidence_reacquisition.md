# 266 独立静止条件付き重力再捕捉と誤判定の時間相関
2027-01-01 / V8 FP64ホスト合成 / 採用保留

## 問いと既存研究
#265 (main 1a0ebcd486be8cd49a0da7318ee8cc17e5f55bc2) の救済更新を独立した静止証拠で制限すると、誤採用と外乱解除後の回復はどう変わるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#265コードと報告を確認。#143–145/#149/#151の偽静止・視差退化の知見を前提に、今回は連続証拠の時間相関と救済だけを許可する方式の限界を比較する。新規の静止検出器やZUPT実装ではない。

## 方法
#265同様の単軸角度KF。真値静止、初期角N(0,sd²)、初期P=.03²、推定0、sd=.03/.06 rad、200Hz/5s、10Hz重力観測、ジャイロ白色雑音.001/sqrt(dt)、角観測雑音.004rad、ノルム雑音.002。ノルム±.03、NIS閾値3.841458821。外乱なし、等ノルム5deg外乱0.5–5s、同0.5–2.5s（端点含む）。各512 seed、腕間共通乱数、#265とは異なるLCG初期系列。独立証拠用に別LCG系列（統計的独立性の厳密な保証なし）。各腕の試行は同じseedの再利用で独立試行数ではない。

hard=通常NISのみ、unrestricted=#265救済（3連続NIS棄却、|gyro|<=.05rad/s、P床3deg²、補正1deg以下になるR、Joseph更新）。oracle=真値で生成した理想静止証拠が3観測連続trueの場合にのみ救済。iid5=外乱中各観測に5%の偽true、burst5=外乱中全期間が偽trueとなる軌跡を確率5%で選ぶ。missing=正常時10%欠測、外乱時false。false/unknownで連続確認数を0に戻す。通常NIS採用は全腕で独立証拠に関係なく許容。観測前の連続true履歴を外乱開始時に自動リセットしないので、開始直後の偽trueは3回未満でも救済可能な場合がある（真の外乱開始は実機で未知）。
別の診断として通常採用からの経過観測回数を飽和カウンタに保存し、3回以上で gravity_stale を立てる。救済は通常採用に数えない。これは重力更新鮮度であり姿勢の精度保証・有効性判定ではない。起動時の猶予もある。証拠は各更新に同期した合成値のみで、実時刻/TTL実装なし。

## 実行結果（ホスト）
tests/gyro_gravity_evidence_reacquisition.js をV8で2回実行しJSON完全一致。1回あたり18432軌跡、18432000伝播、921600観測、930507 assertions PASS。Node CLI/CIは未実行。以下のp99はnearest-rank、角度deg。回復は観測直後に一度0.5deg以内、持続条件なし。

|sd|外乱|方式|最終RMSE|最終p99|外乱中peak p99|外乱救済軌跡/512|外乱全採用数|未flagの誤差>2deg観測数|
|---|---|---|---:|---:|---:|---:|---:|---:|
|.03|persistent|hard|0.86571|4.93600|5.17127|0|434|496|
|.03|persistent|unrestricted|5.00165|5.16881|5.51634|512|21467|22067|
|.03|persistent|oracle|0.18249|0.49075|0.52367|0|0|36|
|.03|persistent|iid5|0.43068|0.51737|0.57363|3|61|105|
|.03|persistent|burst5|1.02237|5.00463|5.17033|21|876|939|
|.03|persistent|missing|0.50261|0.65800|0.68637|0|87|128|
|.06|persistent|hard|2.79143|7.50214|8.10337|0|3059|3507|
|.06|persistent|unrestricted|5.00155|5.16881|5.53538|498|21510|22321|
|.06|persistent|oracle|1.24522|5.36011|5.39216|0|610|933|
|.06|persistent|iid5|1.30481|5.36011|5.39216|3|671|1002|
|.06|persistent|burst5|1.58312|5.28797|5.47642|21|1489|1833|
|.06|persistent|missing|1.95160|6.50214|6.99927|0|1307|1667|

持続外乱では各腕23552汚染観測。偽静止証拠はiid5=1175/23552=4.99%、burst5=966/23552=4.10%（21/512軌跡）。誤判定率が低いburst5でも救済誤採用軌跡が3→21。理論上、独立な偽true率pなら固定3標本の全true確率p³、完全相関ならp、p=.05では0.0125% vs 5%（400倍）。窓の重複・開始時履歴・NIS条件があるためこれは試験の軌跡リスクそのものではない。

clean sd=.06: hard RMSE 2.85131、回復167/289、oracle 0.07097、289/289、missing 0.07092、289/289。release sd=.03: hard最終RMSE 0.81471、oracle 0.07365、iid5 0.07361、burst5 0.07352、unrestricted 0.07479。oracle/iid5/burst5/unrestrictedは解除後0.5deg以内512/512（既に良好な軌跡も含む）。外乱中peak p99はoracle 0.45863、iid5 0.46862、burst5 5.16453、unrestricted 5.51634。最終RMSEだけでは相関誤判定を見逃す。

## 判断
- 静止証拠の連続確認は独立誤判定に有効な候補だが、持続誤判定に弱い。単一センサの低視差等を静止証明としない。
- oracleでさえsd=.06で汚染通常採用610件（救済0件）。救済だけのゲートでは不十分。明示的な運動検知を通常重力更新にも反映するA/Bが必要。ただし unknown（欠測）と moving（積極的な外乱証拠）は分離し、全欠測で常時補正停止する副作用を評価する。
- gravity_staleは通常更新が途絶えたことを通知できるが、誤った通常更新で解除される。sd=.03のunrestrictedではflag率2.105%でありながら未flag誤差>2degが22067観測。単独の品質保証として使わない。初期有効性・証拠鮮度・外乱警告を別項目にする。
- 既存の基本方針や本番フィルタは変更しない。

## 資源（理論）
本番追加CPU/RAM/画像=0。候補の追加確認/ageカウンタ各uint8_tとflag uint8_tで3B payload（#265 reject 1B別、alignment/時刻/source ID別）。10Hzで追加12基本演算×10cyclesと仮定し1200 cycles/s、片コア0.0005%、全体0.00025% (240MHz×2)。証拠生成・時刻検証・既存救済・RTOS・WCETを含まない。既存共有特徴の低視差利用を想定しても判定精度/CPU/画像資源は別途検証。

## 原典
- OpenVINS Zero Velocity Update https://docs.openvins.com/update-zerovelocity.html : inertial/disparity-based detection、低視差の限界、一定速度と静止の区別。本試験はZUPTの再現ではない。
- OpenVINS source https://github.com/rpng/open_vins/blob/master/ov_msckf/src/update/UpdaterZeroVelocity.cpp （外部commit未固定・コード転載なし）。
- M5Stack https://docs.m5stack.com/ja/core/AtomS3R-CAM : 240MHz dual core/BMI270/最大30fps、公称。V1Bも含む現行ページ、実機revision未確認。

## 次回
moving/unknown/stationaryの3値証拠を通常重力更新にも反映する比較、証拠TTL・開始/解除遅延・時間相関・誤判定、品質フラグの誤陰性、独立seed、3D/1kHz/長時間・視覚併用、純FP32 C++、CI/target/実機未検証。
