# 139: 長時間実clone EKF結果と共有frame雑音の3D回帰

2026-12-26 JST。開始main 45f04a3363b63fb80330727997ce7b3b81d67a4e。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、082/137/138、実lifecycleと長時間C++回帰を確認。

## 138のCI実行結果（実C++ホスト、合成センサ）
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51927332192 は24/24 jobs success。host job 160548222220 のログ (2026-12-26 09:20:04 UTC) から以下を転記。200Hz×60秒×8 seed、3条件計288000評価step、画像処理遅延10ms、既知初期姿勢、重力・磁気なし、独立pair雑音0.25deg/軸。実機ではない。

| 画像Hz | trajectory RMSE deg | final RMSE deg | final bias RMSE deg/s | 最大角誤差 deg | seed / accepted / skipped / invalid |
|---:|---:|---:|---:|---:|---|
| 5 | 23.707246 | 36.434571 | 1.4207714 | 72.902495 | 2400 / 0 / 0 / 0 |
| 10 | 3.6201365 | 3.4517272 | 0.2020872 | 8.6251289 | 8 / 4792 / 0 / 0 |
| 20 | 3.6463192 | 2.8526645 | 0.26803299 | 8.4836878 | 8 / 9592 / 0 / 0 |

全条件の同一gyro-only RMSE 23.707246deg、final 36.434571deg。10Hzでtrajectory RMSE 84.73%減、20Hzで84.62%減。20Hzはfinal RMSEで優位だがtrajectory/biasでは10Hzが僅かに優位。8 seedで有意差や最適周期を断定しない。5Hzは140ms制限で全seedとなり画像更新なし。137の重力PI基準とは異なるため改善率の直接比較不可。絶対Yawや実画像精度を保証しない。

## 139の問いと新規回帰（コード保存済み、今回の実行結果未取得）
082のスカラー相関反例を実3D clone EKFに接続する。姿勢cloneの相関と画像測定雑音の時間相関は別物。既存 tests/clone_long_noise_host.cpp を拡張し、独立pair条件3件を保持して10/20Hzのshared条件を追加。40本×60秒×200Hz=480000評価step（最終完了2step/本は別）。同一IMU seed、別vision RNG、同じlifecycle・10ms遅延・ゲート・白色化・Q・初期値。各frameの真値姿勢に独立な右回転雑音SD 0.25/sqrt(2)=0.176777deg/軸を付与し、一度生成したnoisy frameを次pairのreferenceにそのまま利用する。独立pair条件と一次近似で同じ周辺分散、ただし隣接pair相関は共通接空間で一次近似 -0.5。一般3Dでは座標回転で交差共分散が変わる。独立pairモデルとは乱数列の対応が異なるがIMU列は厳密同一。真値姿勢に雑音を付与する合成観測であり実画像の相関モデルの同定ではない。

小角スカラー説明: d_i=e_i-e_(i-1), Var(d_i)=2v, Cov(d_i,d_(i+1))=-v。m個の和の分散はsharedで2v、独立で2mv。これは望ましい相関を利用し得る可能性を示すが、実画像に常に当てはまらず、filterのRMSEを直接予測する式ではない。
今回のfilterは意図的に従来の独立観測仮定のまま。相関補償はまだ実装しない。final bias marginal NEES=e^T P_bb^-1 e（3×3 double Cholesky、正定値/有限を検査）、報告norm SD=sqrt(mean trace P_bb) を全条件に追加。NEES名目期待値3、8 seedの記述統計のみ。姿勢gaugeを含む全Pの逆行列を作らない。改善率をassertせず結果を観察する。既存の5Hz全seed、同一gyro、P数値健全性、観測収支検査を維持。新コードcommit c0cdda9c119d86760e99d34fcb0cf18ac628ce3b、CI run https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51932937712 は確認時点in_progress。ローカルgitはDNS解決失敗、実C++新条件のコンパイル/実行は未確認。

## 資源（理論）
変更はhost試験のみ、本番追加CPU/RAM/画像buffer=0。画像補正1回1ms仮定なら10/20Hzは片core1/2%、2core全体0.5/1%。10Hzは20Hzの半分の補正回数、ただし画像取得/追跡/seed/IMU処理は別。既存12×12 float Pは576B。将来frame雑音3状態を単純に追加して最大15×15とするならP単体900B、差324B（scratch・演算・数値安定性・相関同定は別）。一般密行列演算の立方スケーリングだけなら15³/12³=1.953倍だが既存の構造化処理時間の予測ではない。実測なし。相関モデルを選ばず、基本方針/本番firmware/140ms制約変更なし。

## 原典・再現
- 138 CI host log: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51927332192/job/160548222220
- OpenVINS NEES評価指標 https://docs.openvins.com/eval-metrics.html
- OpenVINS cloneの背景 https://docs.openvins.com/classov__msckf_1_1StateHelper.html
- M5Stack公称仕様 https://docs.m5stack.com/ja/core/AtomS3R-CAM
- 082の固定スカラー実験 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/45f04a3363b63fb80330727997ce7b3b81d67a4e/research/082_shared_frame_noise.md
- 実回帰: g++ -std=c++11 -O2 -Wall -Wextra -Werror -ffp-contract=off -Iinclude tests/clone_long_noise_host.cpp -o /tmp/clone_long_noise_host && /tmp/clone_long_noise_host

次: 139 CIログで相関条件とbias NEES確認、同一IMU/加速度を使う重力PI基準・軽量bias候補と比較、観測遅延・並進外乱・実画像相関評価、実機stack/CPU余力計測。実機未接続。
