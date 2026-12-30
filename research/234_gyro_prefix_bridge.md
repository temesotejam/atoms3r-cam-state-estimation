# 234: 有界prefix再基準化の旧block終端bridge
2026-12-31 JST / 開始main 9cba0a858204827d6b92f92b4af124fad93b275b

## 問いと契約
#233の境界fallbackを、旧block終端の(q,J)を1個保持して消せるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#232/#233と実clone_gyro_history.hpp (blob d9e5af2c913e5ae7c543e2b4d95fe4794ed9b9e6) を確認。#233 push CI検索0件、成否不明。

回転右積、右bias摂動。境界kの到着時、旧prefixに最後の実区間D(k-1,k)を合成してから旧終端E_kを保存し、新prefix P_k=I,J_k=0にする。旧block a、新block b の区間は segment(P_a,E_k) * P_b。合成(A,JA)*(B,JB)=(AB,B^T JA+JB)、segment(A,B)=(A^-1 B, JB-(A^-1 B)^T JA)。同一blockは従来の差分。B>=16なら16標本ring内の最大15区間は高々1回の周期境界を跨ぐ。部分端点は実raw標本の線形補間中点で個別積分する。最初と最後が同一区間なら直接1回。ゼロ長は単位元。

bridgeは旧block ID、新block ID、同一校正/bias/epoch tagに束縛し、gapや校正変更で破棄。欠落・不一致なら候補を拒否（raw再積分へ戻すなら別途品質・期限を再確認）。実ownerのpreflight、温度品質、鮮度、時刻domainを省略しない。単一owner前提。境界最後の区間を保存し忘れると誤差が出ることを負例で確認。

## 合成V8検証
tests/gyro_prefix_bridge_model.js の model() 本体をV8で実行。保存するソースは実行した関数のtoString。Node CLI・C++・純FP32・実機は未実行。格納q/JをMath.fround、他の演算はdouble。200/1000Hz、8秒相当、±20%刻みジッタ、3D時変rate、基準bias [.07,-.03,.05]、db=[.3,-.4,0] rad/s。B=16/64/256、16標本ring、周期境界で長さ1..15を追加試験（実運用のquery分布ではない）。997tickごとtag変更、613tickごとbroken。参照はraw区間直接double積分、変更biasの直接積分も比較。seed=234+Hz。合計assert 134403 PASS、範囲/旧tag負例1620、境界の最終区間欠落負例750。

|Hz|B|正常query|境界cross|部分端点含む|ゼロ長|品質拒否|J最大誤差[s]|一次補正数値誤差最大[deg]|変更bias直接積分との差最大[deg]|旧/新 query指数最大（bias補正前）|
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|200|16|3684|2885|2007|226|2|1.896e-8|1.633e-5|8.748e-3|15/2|
|200|64|1176|647|715|226|2|7.226e-8|1.579e-5|8.084e-3|15/2|
|200|256|582|117|409|226|2|2.128e-7|1.557e-5|8.095e-3|15/2|
|1000|16|18433|14422|10041|1140|11|4.359e-9|3.361e-6|7.693e-5|15/2|
|1000|64|6031|3345|3653|1140|11|2.079e-8|1.408e-5|8.291e-5|15/2|
|1000|256|2995|646|2089|1140|11|5.760e-8|2.015e-5|7.274e-5|15/2|

bridge欠落/別tag拒否 44124件。旧fallbackはraw中点から指数を再計算するモデル。指数数はquery中の個別区間積分だけ（共通bias補正指数は除く）。数値誤差は同一一次近似のdouble参照との差であり、線形化誤差・物理的姿勢精度とは別。全結果を再現するには node tests/gyro_prefix_bridge_model.js。合成tagは実epoch/温度revision/bias識別子をまとめた簡略モデルで、実温度preflight、整数時刻探索や並行ownerは未接続。部分端点は実時刻に対応する区間内比率を直接入力した。

## 資源・採否
- 旧終端q16B+J36B=52B追加の理論payload。832B prefix +52B=884B、別途ID/tag/valid・padding・scratch。3個の64bit ID/tagなら+24B（ABI未測定）。既存raw履歴保持、画像追加0B。
- 最大15区間直接再積分から部分端点最大2指数+共通bias補正1指数へ。bridgeの名目queryは端点/境界既知でO(1)、実preflight/端点検索はO(N)のまま。境界用に追加の合成/差分が必要。境界で旧block終端を作るDは通常IMU回転から再利用するのが前提。
- B256、10Hz、全長15、一様位相仮定では#233の安全側指数試算37.03回/s→30回/s（差7.03回/s）。1000cycle/指数、240MHz×2なら全体CPU 0.00146 percentage point削減の上限試算。実測なし、J維持/bridge追加計算を含めると利益は小さくなり得る。重要なのは境界の最悪指数数を抑えること。既存IMU kernel再利用ができないなら全体負荷が増加し得る。
- 基準biasや温度revisionが変わった区間は単純合成不可。gap前の旧観測を本モデルは保守的に拒否。実運用での採用頻度・WCETと共分散整合を測るまで本番採用しない。

## 一次資料
- https://arxiv.org/abs/1512.02363 Forster et al., SO(3)事前積分とbias一次補正, DOI 10.1109/TRO.2016.2597321。
- https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/performance/speed.html （単精度FPU/doubleソフトウェア、2026-12-31確認、SHA未固定）。
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual-core、最大30fps、2026-12-31確認）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/9cba0a858204827d6b92f92b4af124fad93b275b/tests/gyro_prefix_fp32_model.js

## 次
純FP32 C++のbridge候補と実gyro history preflight接続、D再利用、target cycle/WCET、共分散/owner確定/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合。CI、本番ファームウェア、基本方針変更なし、実機未接続。
