# 237: 同一100ms遅延の固定block事前積分・部分端点モデル
2026-12-31 JST / 開始main e7620d437628949728ac9bd9e9d73b87883fe271

## 問い
#236の16標本では1kHzで15msしか保持できない。#132のcoverage試算を踏まえ、同じ100msの撮影遅延で、全標本prefixを持たず固定長blockの積を保存する案を比較する。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引（関連語検索と末尾）、#132/#236、#236試験ソースを確認した。100msは比較用仮定で実測ではない。

## 方式
raw gyro各区間を保持し、K区間ごとに局所回転と右bias Jacobianをまとめる。合成は #236 と同じ (R_A R_B, R_B^T J_A+J_B)。queryは撮影時刻の部分区間から、次のblock境界までraw再積分、以降の完全blockを時系列に合成し、最後は現在の未完blockの累積値を使用。開始が未完block内ならrawで終端まで進む。平均角速度で代用しない。区間端点と品質検査・温度・epoch・covarianceは別途必要。raw IDとblock IDを検査するが、合成データ内の欠落はblock欠損のみ注入。時刻探索を逆方向線形走査としたため、下記の演算数に探索は含まない。

等周期±20%の下限0.8/fを仮定すると100msを保証するには N=ceil(0.1*f/0.8) 区間（N+1標本）必要。200Hzは25区間、1kHzは125区間。rawは両方式共通。block ringをceil(N/K)+1完成block、未完blockを別1組として、#236の60B/entry（52B回転/J+8B管理）を用いる理論追加容量は dense=60*(N+1)、block=60*(ceil(N/K)+1)+52 B。denseのcurrent/bridge、blockのhead/clock/epoch等追加管理は含まない。実ABIではない。

## 合成実行
tests/gyro_block_lag_model.js。V8の同一関数を実行（Number=FP64、Node CLI/実機未実行）。seed 237、各3秒、3軸時変rate、dt±20%、200/1000Hz、K=4/8/16、3tickごとに100ms遅延query、部分端点は区間内一定rate仮定。raw直接積分を参照、変更bias=(.3,-.4,0) rad/sの直接積分も比較。正常 3483 query、coverage不足0、stale/欠損block拒否 6797 checks PASS。最大名目角度差 2.0351e-13 deg、最大J Frobenius差 1.7585e-16 s、同一一次補正との差 2.0417e-13 deg。最後列は変更bias直接積分との差（一次近似誤差を含む）。独立Jacobian検証・実姿勢精度ではない。

|Hz|K|raw区間容量|query数|直接step平均|block方式step平均|block方式compose平均|最大step/compose|dense/block追加B|変更bias最大差deg|
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|200|4|25|194|20.60|2.49|7.39|4/9|1560/532|2.274e-2|
|200|8|25|194|20.60|4.53|6.97|8/10|1560/352|2.274e-2|
|200|16|25|194|20.60|8.57|9.79|16/17|1560/232|2.274e-2|
|1000|4|125|967|100.42|2.52|27.37|4/29|7560/2032|2.274e-2|
|1000|8|125|967|100.42|4.51|16.93|8/20|7560/1072|2.274e-2|
|1000|16|125|967|100.42|8.53|14.75|16/22|7560/592|2.274e-2|

## 負荷と採否
stepは指数回転・Jr、composeは回転合成・J伝播。毎tickのblock維持はstepとcompose各1（既存D共有時に指数は再計算不要だがJrとcomposeは残る）。同一raw replayを基準に、query毎の直接step数 L、block方式step数 p、compose数 c とし、1step S cycle・1compose C cycleの仮定なら節約 (L-p)*S+(L-c)*C。追加維持費の損益分岐は f_vis/f_imu 倍した値。10Hz、S=1000、C=300仮定で1kHz/K8の平均許容維持費は 1209.66 cycle/tick。片core240MHzでの期限を別評価する。実測ではない。block方式はdenseよりRAMを抑える代わりにquery時の計算が増える。Kは暫定、選択には実遅延分布とtarget cycleが必要。追加画像0B。平均CPU削減を保証しない。

## 出典
- https://arxiv.org/abs/1512.02363 （Forster et al., SO(3)事前積分とbias一次補正）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、GC0308最大30fps、2026-12-31確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e7620d437628949728ac9bd9e9d73b87883fe271/tests/gyro_bridge_fp32_host.cpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e7620d437628949728ac9bd9e9d73b87883fe271/research/132_clone_live_periodic_schedule.md

## 次
純FP32 C++の固定容量block候補と既存historyの品質・時刻preflight接続。D共有とJ維持費、target cycle、長時間tag/epoch・温度・部分端点モデル妥当性・共分散、owner確定と最低視覚観測頻度。基本方針・本番ファームウェア変更なし。CI未登録、Node CLI/RTOS/ESP32-S3/実機未検証。
