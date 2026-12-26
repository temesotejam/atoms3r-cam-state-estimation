# 148: 複数加速度標本による重力再整列と偽静止の反例

2026-12-27 JST。開始main 95e94f5cf8e0fdcee3d2546dcdadfeaf53f3bfbb。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、147本文・試験を確認。基本方針・本番・CIは変更しない。

## 問いと試験
147の誤差予算の初期項を小さくするため、単一標本の代わりに複数加速度標本を平均できるか。今回の評価は再整列時の重力方向誤差のみ。主姿勢、Yaw、長時間coverageは未評価。
`node tests/clone_anchor_window_alignment_model.js`。V8 JS doubleで実行、Node CLI未実行。512 seed (10001..10512)×6条件、各100標本、200Hz、計3072窓・307200標本・12292検査PASS。各条件で同一seed・同一標本を4方式で比較。加速度単位g、重力真値は窓末端の[0,0,1]。雑音各軸0.015g標準偏差の近似正規乱数（xorshift・12一様和）。20/100標本は0.1/0.5s取得枠、先頭末尾間隔95/495ms。相関条件は定常分散のAR(1), rho=.95。回転条件はY軸30deg/s、輸送は既知rateに+0.3deg/sの誤差を加えた近似、実gyro積分ではない。burstは最後20点の水平0.25g、constantは全100点0.25g、biasは全点水平0.02gの固定センサbias。
再整列候補のgate: 平均ベクトルnorm 0.9..1.1g、sqrt(E[|a|²]-|E[a]|²)<=0.04g。これは探索用の分散gateであって静止証明でない。singleは分散0。各方式の誤差はgateによる棄却に関係なく全試行で集計。採用時に5deg超を別計数。

## 結果（合成、RMSE deg）
| 条件 | 単一 | 20点raw | 100点raw | 100点回転補償 |
|---|---:|---:|---:|---:|
| 白色雑音 | 1.2652 | 0.2703 | 0.1246 | 0.1462 |
| 相関雑音 | 1.2406 | 1.0539 | 0.7010 | 0.7048 |
| 回転 | 1.2652 | 1.4490 | 7.4237 | 0.1467 |
| 末尾burst | 14.0902 | 14.0374 | 2.8628 | 2.7888 |
| 持続並進 | 14.0902 | 14.0374 | 14.0343 | 13.9601 |
| 加速度bias | 1.7077 | 1.1758 | 1.1503 | 1.0765 |

白色雑音100点のp95=0.2126deg、相関雑音100点=1.2088deg、bias100点=1.2957deg。回転時raw100は512/512棄却、回転補償100は512/512採用。burstは単一・20点とも512/512採用かつ5deg超、100点は両方式512/512棄却。持続並進は全方式512/512採用かつ5deg超。回転補償で静止証拠が得られるわけではない。bias条件の輸送方式のわずかな改善は符号が偶然相殺したもので一般化不可。

## 理論と実装候補
白色雑音なら平均分散sigma²/N。定常AR(1)では平均分散sigma²*(N+2 sum_{k=1}^{N-1}(N-k)rho^k)/N²。N=100, rho=.95で分散係数0.31445、実効独立標本数3.1802。白色仮定の1/sqrt(N)で初期予算を縮小してはいけない。持続加速度0.25gはatan(.25)=14.036degの重力方向偏差を生むがnorm=1.0308g。標本数を増やしても除去不可。
回転補償は各ベクトルを共通フレームへ変換して平均し、窓末端へ戻す。実装候補は積算sum3 float、sumSq float、count uint32、epoch uint32、開始/最終時刻uint64各1、基準姿勢quat float4 =56B（ABI/追加状態別）。重複しない窓を使用すれば標本バッファ0B、既存姿勢履歴と時刻同期を活用する前提。200Hz・追加200cycles/標本仮定で片core 0.833us/標本、240MHz×2core合計0.00833%。実機測定なし。窓終了処理、同期、姿勢取得費用を含まない。100点は約0.5sの取得待ちが必要で、通常姿勢出力を停止させない。途中欠測・epoch変更で破棄、外部の信頼根拠とfresh visual vetoは別に維持する設計候補。今回未実装。
147の初期項はノイズ相関、加速度bias、残留並進、回転輸送誤差を分離して評価する必要。今回のp95は合成分布の記述統計で、予算上界/保証ではない。次は同一3D長時間モデルに窓再整列を接続し、初期項とage項を独立校正seedで比較する。

## 一次資料
- Mahony, Hamel, Pflimlin (2008), Nonlinear complementary filters on the special orthogonal group, https://doi.org/10.1109/TAC.2008.923738 （姿勢とgyro bias推定の背景、今回の窓gateは独自設計）。
- OpenVINS開発者資料 https://docs.openvins.com/update-zerovelocity.html （慣性・画像の静止判定と限界、今回のgateとは別）。
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM_AI_Chatbot （SoC公称240MHz dual-core）。
- 147固定参照 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/95e94f5cf8e0fdcee3d2546dcdadfeaf53f3bfbb/tests/clone_anchor_budget_calibration_model.js
試験commit 78db688dbe0dcbadc9e4b855f40064aca1ff6bee、blob 12cd3f3df8a2da0305596dbeacdc0a9d41b5c50c。外部コード転載なし。

## 次回
3D長時間モデルへ複数標本再整列を接続、初期/age項を分けた独立seed校正、欠測・bias分布変化、再試行、145の連続投影・追跡ID/epochと鮮度接続、軽量方式とclone EKF同一C++比較。実画像、実機CPU/RAM/stackは未検証。
