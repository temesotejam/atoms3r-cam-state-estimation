# 152: 初期誤差とage項の分離校正・独立走行評価

2026-12-27 JST。開始main c6f578380143e32e303d83dc87990597ce157dbf。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、151本文・試験を確認。基本方針・本番・CI不変。

## 問い
151の初期誤差不確かさがage項まで膨張させる問題を、別データでage係数を固定し、残差に対する初期項校正をすることで緩和できるか。151の3D quaternion試験（60s/200Hz、10Hz人工視覚bias補助、10ms遅延、45s外部静止宣言、0.5s回転補償窓、clean/outageペア）をそのまま再利用。姿勢そのものは変えず予算の比較のみ。実画像・主推定器・実機は対象外。

## 方法
A = window-wideのraw budgetから1degを引いたage積分（0.33/0.58deg/s）、I = 各方式の初期項（reset前1deg、reset後small=.25deg、adaptive=151の5block指標）。一括 B=c(I+A) に対して分離 B=c0 I+ct A。ageの学習: nominal seed 8001..8024、rho=.95 seed 9001..9024の別ペアについて、max_{A>=0.1deg} max(0,(E(t)-E(reset))/A(t)) を求める（reset前E(0)=0）。両走行の最大、群ごとの経験80%点（24中20番）、群の最大をctに固定。初期の極小分母を避ける探索上の0.1deg条件であり、ageの真の物理上界ではない。残差校正は151と同じ通常1001..1040、相関6001..6040の40ペアずつ、全時刻・両走行の max(0,(E(t)-ct A(t))/I(t)) の39番順序統計量、群の最大をc0とする。初期誤差とageが独立とは仮定しない。両項を足した最終予算で評価。151一括係数を再現し、追加学習データも含めた一括64ペア/群（62番）を公平性の補助比較に追加。独立seed評価群は151と同じ（従って研究回間の完全なblind testではない）。閾値8deg以下を利用可能と定義するだけで、実際の重力補正許可・精度ではない。

## V8合成結果
608走行、7296000 step、36480 periodic state checks、151係数・coverage回帰、各予算の有限/非負・reset時ageゼロの検査 PASS。Node CLI未実行。再現: node tests/clone_anchor_split_budget_model.js

age群係数 3.880 / 3.755、ct=3.880。

| method | c nominal | c rho.95 | c max |
|---|---:|---:|---:|
| joint-wide-151 | 2.283 | 2.786 | 2.786 |
| joint-adaptive-151 | 2.283 | 5.230 | 5.230 |
| joint-wide-pooled | 2.208 | 2.638 | 2.638 |
| joint-adaptive-pooled | 2.208 | 5.176 | 5.176 |
| split-fixed-small | 1.008 | 5.279 | 5.279 |
| split-adaptive | 1.008 | 5.230 | 5.230 |

| 条件 | 方式 | 全時刻適合ペア | 全体利用可% | reset後利用可% | 利用可時超過/標本 |
|---|---|---:|---:|---:|---:|
| nominal | joint-wide-151 | 64/64 | 18.908 | 37.821 | 0/290432 |
| nominal | joint-adaptive-151 | 64/64 | 9.133 | 25.858 | 0/140288 |
| nominal | joint-wide-pooled | 64/64 | 20.525 | 41.053 | 0/315264 |
| nominal | joint-adaptive-pooled | 64/64 | 9.300 | 26.191 | 0/142848 |
| nominal | split-fixed-small | 64/64 | 12.242 | 34.788 | 0/188032 |
| nominal | split-adaptive | 64/64 | 12.317 | 34.855 | 0/189184 |
| bias2 | joint-wide-151 | 22/32 | 18.908 | 37.821 | 11788/145216 |
| bias2 | joint-adaptive-151 | 32/32 | 9.133 | 25.858 | 0/70144 |
| bias2 | joint-wide-pooled | 21/32 | 20.525 | 41.053 | 16378/157632 |
| bias2 | joint-adaptive-pooled | 32/32 | 9.300 | 26.191 | 0/71424 |
| bias2 | split-fixed-small | 32/32 | 12.242 | 34.788 | 0/94016 |
| bias2 | split-adaptive | 32/32 | 12.317 | 34.855 | 0/94592 |
| correlated | joint-wide-151 | 32/32 | 18.908 | 37.821 | 0/145216 |
| correlated | joint-adaptive-151 | 31/32 | 9.098 | 25.717 | 42/69873 |
| correlated | joint-wide-pooled | 32/32 | 20.525 | 41.053 | 0/157632 |
| correlated | joint-adaptive-pooled | 31/32 | 9.264 | 26.048 | 49/71149 |
| correlated | split-fixed-small | 31/32 | 12.242 | 34.788 | 54/94016 |
| correlated | split-adaptive | 31/32 | 12.269 | 34.663 | 59/94223 |
| rho99 | joint-wide-151 | 31/32 | 18.908 | 37.821 | 26/145216 |
| rho99 | joint-adaptive-151 | 26/32 | 9.133 | 25.858 | 833/70144 |
| rho99 | joint-wide-pooled | 31/32 | 20.525 | 41.053 | 115/157632 |
| rho99 | joint-adaptive-pooled | 26/32 | 9.300 | 26.191 | 864/71424 |
| rho99 | split-fixed-small | 26/32 | 12.242 | 34.788 | 1105/94016 |
| rho99 | split-adaptive | 26/32 | 12.317 | 34.855 | 1125/94592 |
| falseStatic | joint-wide-151 | 0/16 | 18.908 | 37.821 | 36320/72608 |
| falseStatic | joint-adaptive-151 | 0/16 | 9.133 | 25.858 | 24832/35072 |
| falseStatic | joint-wide-pooled | 0/16 | 20.525 | 41.053 | 39424/78816 |
| falseStatic | joint-adaptive-pooled | 0/16 | 9.300 | 26.191 | 25152/35712 |
| falseStatic | split-fixed-small | 0/16 | 12.242 | 34.788 | 33408/47008 |
| falseStatic | split-adaptive | 0/16 | 12.317 | 34.855 | 33472/47296 |

## 考察
- 通常条件の一括大(151)は全時刻64/64、利用可18.908%。分離適応は64/64、12.317%、reset後34.855%。同じ合成姿勢に対する誤差予算のみを比較。
- 分離適応の相関.95は31/32、未知のrho=.99は26/32、bias2は32/32。誤静止は32/32走行が5deg超reset。分布外や静止誤認の保証はない。
- ctを固定した後の走行単位残差校正が適合予算の構築に使えるが、age係数は真のジャイロバイアス推定値ではない。学習・校正・評価の乱数seedは異なるが、シミュレータは共通。繰り返し参照した評価群で最終採否を決めない。未知の実機分布の保証なし。
- 次回は未知seed群、温度相当bias変動、欠測/epoch/retryを含む独立条件、あるいはC++の既存clone EKFと同一入力で比較。誤静止は独立根拠・視差vetoが必要。

## 資源
既存ageと初期項が別保持なら2係数を用いた2乗算1加算（従来1乗算1加算）。実行時に従来raw一変数のみならage/初期項分離にfloat 1個4B追加、可変係数も1個4B増、計0..8B設計値。画像・生標本追加0B。151の適応指標24Bは別途必要。仮に追加10cycles/200Hz更新、240MHz、0.0417us/回、片core0.000833%、2core全体0.000417%。演算/メモリアクセス/OS等の実測ではない。校正はホスト上。C++・FP32・実機・真値は未検証。

## 一次資料
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM
- Angelopoulos & Bates, A Gentle Introduction to Conformal Prediction and Distribution-Free Uncertainty Quantification, https://arxiv.org/abs/2107.07511 （学習集合分離・交換可能性の下での周辺coverage、今回の実機保証ではない）
- 基準151 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c6f578380143e32e303d83dc87990597ce157dbf/tests/clone_anchor_adaptive_long_model.js
