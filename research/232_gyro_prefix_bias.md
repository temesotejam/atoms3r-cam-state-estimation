# 232: SO(3) 累積回転・bias Jacobianによる任意区間の名目姿勢再伝播
2026-12-31 JST / 開始main 547dce869e29bbc9088b44b16147f53b9f8bf700

## 問い
#231では非ゼロ再伝播の姿勢kernel数が減らなかった。#127の左補正恒等式とbias変更時の再積分、#105の非可換性・端点分割、現行clone_gyro_history.hpp（blob d9e5af2c913e5ae7c543e2b4d95fe4794ed9b9e6）を踏まえ、固定基準biasの累積SO(3)と右摂動Jacobianから任意の撮影時刻以降の回転を少数の指数写像で取得できるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引と#231/#127/#105、実historyを確認。本番コード変更なし。#231 push CI検索0件（成功・失敗不明）。

## 数式と契約
body-to-world、右積、gyro rad/s。各区間の平均rateは現行historyと同じ端点線形補間の中点（ただし試験はdouble、等間隔）。D_k=Exp((w_k-b0)dt)。prefix P_i は基準からの回転、J_i は P_i(b0+db) ≈ P_i(b0)Exp(J_i db) の右Jacobian。
- 更新: P_{i+1}=P_i D_k、J_{i+1}=D_k^T J_i - Jr((w_k-b0)dt)dt。
- 標本境界a,b間: D_ab=P_a^-1 P_b、J_ab=J_b-D_ab^T J_a。Jの単純差は非可換回転で不正。
- 区間合成: (A,JA)*(B,JB)=(AB,B^T JA+JB)。
- 任意端点は両端の部分区間のみ直接積分。同一区間内は直接1回。部分区間を全区間prefixから無理に分割しない。現行の離散モデルと同じ分割が前提、連続時間真値とは異なる。
- bias変化なしでは名目回転は代数的に厳密。変化時は D_ab Exp(J_ab db) の一次近似。大きな変化・長い基準区間・品質不明時は正確な再積分。試験値を保証閾値にしない。
- prefixは同一epoch、基準bias、温度校正revision、連続性、実標本IDに束縛。maxGap/温度品質/鮮度を別途検査し、上書きやgapを越えて使わない。FP32で長時間累積したJの差の桁落ち、再基準化の演算費、ring wrapを要検証。基準biasが変わってもprefixへ異なるbiasの区間を継ぎ足さない。
- この式は名目姿勢専用。MEKFのP、F/Q、clone相関、加速度観測・他の更新を省略してよいことを意味しない。補正済みanchorからの出力または名目候補に限定し、共分散整合と単一owner commitは別途。

## 合成ホスト実行
tests/gyro_prefix_bias_model.js（blob 7cb12e7b97c523cbccb6a88efb00bacfad9b7dda）をV8で実行。再現: node tests/gyro_prefix_bias_model.js（Node実行自体は未確認）。seed232、16標本、200/400/1000Hz、各rate成分±2/±20rad/s一様、基準bias成分±0.1rad/s、各300範囲=1800範囲（部分端点1440、同一標本区間458、最大15区間）。bias変化ノルム0.01/0.1/0.5/2rad/sを各範囲に試行、7200比較。参照は変更biasで全対象区間を直接doubleクォータニオン積分。固定bias最大差1.46e-14deg、1e-5rad/s摂動の一次近似と直接積分の最大差1.81e-12deg。stale bias誤差の上界||db||Tも7200件確認。assert PASS。センサ雑音/真値/実機ではない。

200Hz、各rate成分±20rad/s、300範囲の比較（deg）:
|bias変化ノルム rad/s|旧bias放置RMSE|一次補正RMSE|一次補正最大|
|---:|---:|---:|---:|
|0.01|0.02227|0.000000433|0.000001813|
|0.1|0.22273|0.00004327|0.00018133|
|0.5|1.11363|0.001082|0.004538|
|2|4.45446|0.017323|0.072838|

400Hz/±20/2rad/sで最大0.010071deg、1kHzで0.000776deg。ただし16標本固定で保持時間も75/37.5/15msに短縮されるため、同じ時間幅での周波数比較ではない。実際の観測誤差や許容biasを保証しない。ゼロ長、異常timestamp、gap、温度履歴、FP32、実C++回帰未実施。

## 資源・採否
FP32 prefix q(16B)+J(36B)×16=832B追加の理論payload（qのみ256B）。時刻・ID・世代の追加分、ABI/stack、再基準化scratchは別。画像追加0B。既存history 400B/thermal784Bは保持。境界を既知とすれば任意区間の名目queryはO(1)、端点探索・品質検査は別で現行線形走査のままなら全体O(N)。
最大15区間の直接積分に対し、安全側のquery上限は部分指数2＋bias補正指数1=3（最大80%削減の上限比較、両端標本一致なら0＋1）。queryは回転合成・Jacobian変換を要し、指数回数とCPU時間は同じではない。
重要: cacheの構築を毎IMU周期に別計算する場合、200Hz+10Hz×3=230指数/s vs 10Hz×15=150指数/s（最大区間を毎回再伝播する仮定）。むしろ増える。既存の通常伝播Dを再利用できる場合は追加指数が10Hz×3=30/sに減り得るが、J更新は200回/s必要。15→3回で節約する指数を1回1000cycleと仮定し、query追加費/再基準化を無視するとJ更新に使える上限は600cycle/IMU更新（400Hzで300、1000Hzで120）。全体CPU削減上限0.025%（240MHz×2）にすぎない。逆に200Hzの高周期公開用に毎回15区間の再伝播を行う#127用途なら再利用価値が上がる可能性。実際の区間長分布、cache hit、reuse可能なD、J計算・メモリ、WCETを測定して採否を決定。毎IMUでの別計算を無条件採用しない。

## 一次資料
- https://arxiv.org/abs/1512.02363 （Forster et al., On-Manifold Preintegration, DOI 10.1109/TRO.2016.2597321、バイアスの一次補正）
- https://borglab.github.io/gtsam/ahrsfactor/ （回転事前積分の公式説明、上流SHA未固定、外部コードコピーなし）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual-core、BMI270、公称最大30fps、2026-12-31確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/547dce869e29bbc9088b44b16147f53b9f8bf700/include/clone_gyro_history.hpp

## 次
FP32 prefixの長時間差分・ring wrap・再基準化を検証し、実C++のD再利用経路と正確なreplayを同条件cycle計測。低頻度視覚補正のみで総負荷が増えるなら採用せず、高周期公開用途と分離。共分散伝播/owner確定、backlogと最低視覚頻度、#225/#223/#216/#217/#207統合も継続。基本方針・本番・CI変更なし、実機未接続。
