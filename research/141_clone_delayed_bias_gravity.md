# 141: 同一合成センサ・10ms遅延での軽量視覚bias補助比較

2026-12-26 JST。開始main 9439c3a88304667d329a5d1f2d79537c50258a09。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引末尾、137/140と既存長時間C++試験を確認。140 CI run 51939533427 全24 jobs success。host logから下記を取得（実機でない）。

## 140実C++ CI結果
| 方式 | 加速度条件 | 60s SO3 RMSE deg | 20–30s RMSE deg | 30–60s RMSE deg | 最終RMSE deg |
|---|---|---:|---:|---:|---:|
| fixed Tilt | clean | 5.375923 | 5.5472335 | 5.8747138 | 10.731625 |
| fixed Tilt | 0.25g | 7.4229344 | 14.900116 | 4.8128839 | 8.7827463 |
| adaptive PI | clean | 3.3584 | 4.433444 | 2.7091669 | 2.4925321 |
| adaptive PI | 0.25g | 6.8917133 | 14.338103 | 4.2187732 | 3.4602681 |

全4方式の重力採用数96000/96000（8 seed）。水平加速度をnorm gateでは排除できない。既存clone EKF 10Hz独立/共有 RMSE 3.6201365/1.3543434deg、20Hz 3.6463192/2.0463641degを再確認。cloneは加速度入力なし、視覚への並進外乱なしなので、外乱耐性の実画像比較ではない。

## 問い・今回の合成モデル
137のbias補助を140の乱数・運動・重力基準と一致させ、10ms観測遅延、共有frame相関を追加する。tests/clone_delayed_bias_gravity_model.js (commit b3e320a1cb835c2baac2c8c745a9c5de68df78fc, blob 371ff482ae0ff998ab4880cddc1245ff42c53649) をV8で実行し、同じ関数を保存・再取得一致確認。Node再現: node tests/clone_delayed_bias_gravity_model.js 。8 seed (1..8)、各60s、200Hz、5方式×2条件、960000 step、62562 checks PASS。C++と同じxorshift32/12 uniform和、gyro/accel/visionの独立stream、真値角速度、bias random walk、雑音SD、初期姿勢、PIゲイン1.5/.08、bias norm clamp .2rad/s。C++ floatとJS double、実装の回転近似等が異なりビット一致は要求しない。PI RMSE差はclean .0001602deg、stress .0001134deg（C++との差）。独立visionは相対回転の終端右摂動0.25deg/軸、共有visionはframeあたり0.25/sqrt(2)deg/軸の右摂動。C++のカメラ外部回転は理想既知でJSはbody座標で評価。視覚雑音モデルの周辺分散一致は一次近似。真値画像回転を生成するのみ、画像追跡は未再現。

gyroだけの相対積分Deltaを別に持ち、画像capture時に r=Log(Delta_visual^-1 Delta_gyro) を保存して新しい区間へ切替。10ms後にnorm(r)<=5degなら b_hat += (1-exp(-T/8))*r/T 。PIと同じbiasを使用、姿勢へ直接視覚補正も再伝播も行わない。区間内の時変bias、回転による感度J、待機中のbias更新の補償は省略。最初の画像はseedのみ、最後の画像pairは60sの評価終了時点でまだpending（8本合計8）。10/20Hzの実採用4784/9584、棄却0。欠測・再順序・実queue・不正入力の試験ではない。水平0.25gは20<t<=30sの加速度だけへ加え、画像の並進視差は含まない。

## 今回の実行結果（JS合成）
| 条件 | 方式 | 60s RMSE deg | 最終deg | 20–30s deg | 30–60s deg | 最終bias deg/s |
|---|---|---:|---:|---:|---:|---:|
| clean | PI | 3.35824 | 2.49236 | 4.43329 | 2.70891 | .20591 |
| clean | independent 10Hz | 3.37744 | 3.50073 | 3.58468 | 3.60939 | .21815 |
| clean | independent 20Hz | 4.18703 | 5.07004 | 4.39193 | 4.72861 | .38496 |
| clean | shared 10Hz | 2.39242 | 2.34250 | 2.55796 | 2.41936 | .07262 |
| clean | shared 20Hz | 2.39883 | 2.35899 | 2.55253 | 2.43931 | .07012 |
| 0.25g | PI | 6.89160 | 3.45989 | 14.33804 | 4.21851 | .51994 |
| 0.25g | independent 10Hz | 6.33407 | 2.74613 | 13.90695 | 3.20468 | .21810 |
| 0.25g | independent 20Hz | 6.85563 | 4.78051 | 14.04669 | 4.68576 | .38462 |
| 0.25g | shared 10Hz | 5.99281 | 1.69836 | 13.69689 | 2.42481 | .07387 |
| 0.25g | shared 20Hz | 5.99495 | 1.71498 | 13.69593 | 2.44250 | .07138 |

clean共有10HzはPI比28.76% RMSE低下、独立20Hzは24.68%増加。共有10Hzでも外乱中13.70deg、bias補助だけでは誤重力方向の直接補正を止められない。外乱後の回復改善と外乱中の精度を区別する。既存clone共有10Hzの1.35degより軽量候補2.39degは悪いが、状態・計算量が小さい。比較は同一合成入力仕様であってFP32同一実装・実画像・統計的有意性を保証しない。8 seedと探索用固定ゲインで一般化不可。絶対yawは未観測。

## 資源と次の問い
FP32設計案: PI q+bias 28B、相対積分q16B、pending残差12B、due uint64 8B、時刻参照8B、valid等は別。合計72Bの列挙した状態のみ（ABI、scratch、画像処理、履歴、同期除外）。既存clone共分散12x12 floatは576B（状態全体でない）。追加200 quaternion積分/s + 10/20 residual log/update/s、各1000/2000cycles仮定で220k/240k cycles/s、240MHzデュアルコア全体0.0458/0.0500%（片core倍）。画像追跡・OS・同期・I2Cは別。追加画像buffer 0Bは既存相対観測再利用の仮定。実機未接続、実機CPU/RAM未測定、本番追加0、CI構成は変更しない。
次は重力gateの方向innovationを用いる候補（初期傾き誤差・bias蓄積でも棄却し続けない設計）、視覚回転の並進視差/外れ値、同一C++でbias補助比較。方向ゲートだけで重力と並進を一般に分離できるとは主張しない。基本方針変更なし。

## 一次資料・再現根拠
- 140 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51939533427/job/160586674275
- C++基準固定版 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/9439c3a88304667d329a5d1f2d79537c50258a09/tests/clone_long_noise_host.cpp
- Mahony et al. 2008, SO(3)相補observerとbias推定（著者抄録） https://doi.org/10.1109/TAC.2008.923738
- Forster et al., 2017, SO(3)事前積分・bias感度（原著抄録） https://arxiv.org/abs/1512.02363
- M5Stack公称仕様 https://docs.m5stack.com/ja/core/AtomS3R-CAM
