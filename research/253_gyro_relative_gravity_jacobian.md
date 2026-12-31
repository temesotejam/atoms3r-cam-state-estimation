# 253: 相対誤差9状態への重力観測ヤコビアン
2027-01-01 JST / 開始main 867af9f5b0006cf5994273fd03193d9f608a135a

## 問い
#252の9状態（現在−参照相対誤差 r、gyro bias誤差 b、参照姿勢誤差 a）へ現在の重力観測を接続するとき、相対状態だけを更新する近似は成立するか。基本4文書、索引（特に#078–081、#140–148、#245–252）、#252本文/コードを確認。#252 push workflow検索0件、CI未確認。従来の重力基準を再検証するのではなく、新しい相対座標への観測接続を切り分ける。

## 導出
Rはworld-to-body、R_true=Exp(-[delta]x)R、M=R_current R_ref^T、delta_current=r+M a。g=R_current [0,0,1]^T。単位重力方向の一次変化は [g]x delta_current。gの接平面の正規直交2行基底Bを選び D=B[g]x とすると、重力観測 H=[D,0,D M]（2x9）、視覚相対回転とは異なり参照姿勢のtilt成分も含む。共通yaw gauge n=(0,0,R_ref e_z) は H n=0。既知の世界yawが得られるわけではない。重力方向の符号は加速度計のspecific-force規約と合わせる必要がある。

## ホスト合成（V8）
tests/gyro_relative_gravity_jacobian.js (blob 5c405efaaedeff74a9c0c886e79d2411e8287656)。seed=2532027のLCG+Box-Muller。12姿勢×相対標準偏差0.0001/0.001/0.01rad×参照標準偏差0.02/0.08rad=72条件、各256独立標本、計18432。相対/bias/参照間にLで相関を作る。観測接平面雑音sigma=.004、線形真値y=Hx+noise。有限差分で符号/接平面ヤコビアンを独立検証。比較: FP64絶対座標、FP64相対座標、FP32模擬相対座標、参照項を省略したFP64。Joseph更新、2x2逆行列は試験専用。注入・resetなし。NIS閾値5.991464547(2自由度95%)の超過は診断のみで、全標本を更新した結果であり実際の棄却後RMSEではない。

| 指標 | 正しい相対FP32 | 参照項なしFP64 |
|---|---:|---:|
| 事前tilt RMSE | 5.20458deg | 5.20458deg |
| 更新後tilt RMSE | 0.323504deg | 5.531012deg |
| 平均NIS (期待2) | 1.998202 | 343.057539 |
| NIS閾値超過 | 922/18432 | 16039/18432 |
| 接平面NEES平均 (期待2) | 2.024984 | 1.863774 |

最大Hnノルム1.665e-16、純yaw分散0.09rad²追加でgain最大差2.688e-14、有限差分誤差2.499e-7、絶対/相対FP64 posterior相対差3.946e-16、FP32模擬接平面posterior共分散の最大相対差1.9352e-5。全assert PASS、保存後コードをV8で再実行した。接平面NEESは正しいHで投影した残差と各方式のposterior（正方式はFP64参照）で評価。誤方式の平均NEES単独では不具合を捉えられない。参照tiltが支配する合成条件であり、実画像・実機性能ではない。

## 資源試算（仮定）
D M生成18 MAC、P H^Tで追加54 MAC、H(P H^T)で追加12 MAC、計84 MAC/重力更新（参照項なしの疎演算比較、Joseph K H・reset・係数/基底生成など別）。200Hzなら16800 MAC/s、10 cycle/MAC仮定で両240MHzコア合計0.035%（該当部分のみ、片コア0.070%）。Hの追加6 FP32係数24B（既存回転行列Mを再利用）、永続共分散324B変更なし、画像バッファ0B。実CPU時間・スタック・WCET未測定。100–200Hzの重力補正は候補、必須周期ではない。

## ハード更新（公開仕様）
M5Stack公式更新履歴によると2026-12-29にC126-CAM-V1Bが登場、BMM150を削除。BMI270、GC0308、8MB Flash/PSRAM、240MHz dual coreは公式比較表上同じ。従来C126-CAMはBMM150搭載。#001/#003の旧版前提とPROJECT_POLICYの想定は機種識別が必要。磁気観測は任意能力として扱い、未搭載・無効を明示し、既存yawの絶対方位保証をしない。実機・M5Unified初期化互換性は未確認。基本方針/本番コードは変更しない。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà, error-state rotations)
- https://docs.openvins.com/fej.html (observability, global yaw)
- https://docs.m5stack.com/ja/core/AtomS3R-CAM (更新履歴・比較表、2027-01-01 JST確認)
- https://shop.m5stack.com/products/atoms3r-camera-kit-8mb-psram-v1b (メーカー商品情報)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/867af9f5b0006cf5994273fd03193d9f608a135a/tests/gyro_nested_closed_loop.js (#252座標定義)
外部コード移植なし。

## 次
#252閉ループへrank2重力更新・非零resetを接続し、全体yaw gauge輸送とNEES/NISを検証。並進加速度外乱・共有観測雑音・40ms遅延の共通乱数比較を実施。V1BのM5Unified初期化/磁気欠測の監査。純FP32 C++・実画像/同期、#242 atomic D/F、#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合。Node CLI/新CI/実機未確認。
