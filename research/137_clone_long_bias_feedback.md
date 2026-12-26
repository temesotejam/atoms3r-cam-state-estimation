# 137: 長時間3D姿勢・相対画像回転による軽量bias補助

2026-12-26 JST。開始main 058890844f0ef80abc8027a530b033c12512fdf8。README/AGENTS/PROJECT_POLICY/TINY_NN/研究索引、081/082/084/127/136を確認。136の最後のcode commit d3c30099f6ec706dd6cb5c6204caceeec83866a3 とモデルcommit 62e847e0c450c2b508a43fbf06ec26ae5aeeec21 のActionsはsuccess、後者run 51914052729 の全24 jobs success（owner-queue-smokeビルド含む、実機実行ではない）。索引のみの開始mainに対応するpush runは返らなかった。

## 問い
081の約2秒clone NEES/NIS、082の60秒スカラー相関、084の無雑音実C++とは別に、60秒任意軸運動で重力補正付きIMU単独と、理想的な相対画像回転でgyro biasだけを補助する小型候補を比較する。既存clone EKFそのものの検証ではない。姿勢への直接画像補正は意図的に除き、bias補助の効果を分離する。

## モデルと再現
tests/clone_long_bias_feedback_model.js (commit a9598379df6f107c37258a60512486d2c75d0c39, blob 48fc23231187aaf9a4b802dfc533a8991315b569)。V8上で関数を実行後、同じ関数をファイル化・再取得一致確認。Nodeでは node tests/clone_long_bias_feedback_model.js 。16独立seed (1..16)、各60s、200Hz、4方式×2条件、計1,536,000 IMU step、7810 assertions PASS（有限、単位q、bias上限、観測数収支、基準条件一致、SO3簡単な自己一致）。JS倍精度。初期真値・推定q=identity、bhat=0。body-to-world q、右乗算。真値角速度は3軸sin/cosの決定論的非可換運動、初期bias各軸Gaussian 0.012rad/s SD＋緩やかな周期変化振幅0.003/0.003/0.004rad/s、gyro標本白色雑音0.015rad/s SD、重力方向各軸雑音0.015g SD。加速度は重力のみ（並進加速度なし）、磁気なし、外部校正は理想。
全方式で同じIMUと重力PI型補正（e=measured_g × predicted_g、kp=1.5、ki=.08、bias norm上限 .2rad/s）。Mahony系の発想を使う簡易離散モデルで、既存IMU実装・原論文の厳密再現ではない。画像付き候補は別のgyroのみの相対積分Δg（重力補正項なし、時変bhatを使用）を保持し、各pairで r=Log(Δv^-1 Δg)、bhat+= (1-exp(-T/8))*r/T、norm(r)>5degなら棄却。r/Tをbody biasと近似するため回転が大きいと感度Jの近似誤差が増える。画像は真値相対回転への独立右回転雑音各軸0.25deg SD、5/10/20Hzでpairあたり同じSDという仮定。異なる画像周期の雑音系列は独立、IMU共通。遅延・画像追跡・共有frame相関はなし。欠測条件では25<t<=35sの全画像pair欠測（次の短pairは利用できる仮定）、37pairごと20deg外れ値。欠測中もIMUは継続。外れ値・欠測以外の再現条件はcleanと同一。ゲート閾値・時定数は探索設定で最適化していない。

## 実行結果（合成、degとdeg/s）
trajectory RMSEは全時点と全seedのSO3 geodesic誤差の二乗平均平方根（独立検定でない）、final/35sはseed間の固定時点RMSE、biasは3軸norm RMSE。絶対方位を観測する試験でなく、既知初期姿勢に対するドリフト込み誤差。
| 条件 | 画像Hz | trajectory RMSE | final RMSE | final bias RMSE deg/s | 35s RMSE | 採用/棄却/欠測（16本合計） |
|---|---:|---:|---:|---:|---:|---:|
| clean | 0 | 4.6981 | 5.7920 | .3840 | 5.7551 | 0/0/0 |
| clean | 5 | 2.3431 | 2.9185 | .3072 | 2.5511 | 4800/0/0 |
| clean | 10 | 2.4318 | 2.9713 | .3629 | 2.6935 | 9600/0/0 |
| clean | 20 | 2.3635 | 3.6225 | .3859 | 2.3185 | 19200/0/0 |
| dropout | 0 | 4.6981 | 5.7920 | .3840 | 5.7551 | 0/0/0 |
| dropout | 5 | 2.3201 | 3.1193 | .3091 | 2.4970 | 3888/112/800 |
| dropout | 10 | 2.6153 | 3.3469 | .3730 | 2.9090 | 7792/208/1600 |
| dropout | 20 | 1.9351 | 3.1303 | .3996 | 1.8518 | 15568/432/3200 |

clean 5Hzのtrajectory RMSEは約50.1%減。20Hzが常に優位ではない。20Hzのfinal bias RMSEは基準よりわずかに悪化、欠測時のRMSE改善は全seed平均であり欠測自体が有益との結論ではない。一次近似 r=T*δb+ε、独立・固定pair角度分散 σ²なら単一観測bias SD=σ/T、単位時間あたり情報量 f*T²/σ²=1/(f*σ²)。σ=.25degなら5/10/20Hzで1.25/2.5/5deg/s。高頻度化でbias観測が悪化し得る反例であり、実画像の周期依存雑音/共有frame相関（082）や積分gyro誤差を含めると変わる。既知初期姿勢でも過去に蓄積したyaw誤差はbias補助だけでは直接除去しない。基準のPIゲイン・候補ゲイン未調整、初期姿勢誤差/並進/長時間観測不能/真値に依存しない再seed/遅延未評価。採用判断は保留。

## 資源
追加状態Δg=4 float=16B（既存bias再利用）、別の参照時刻8Bと期間/ゲート状態等は別。単純候補では200 extra quaternion propagation/s + f回の残差logと3軸更新/s、追加画像buffer 0B（既存相対回転観測を再利用する仮定）。1 propagation=1000cycles、1 visual residual/update=2000cyclesの仮定なら5/10/20Hzで210k/220k/240k cycles/s、240MHz×2の全体0.04375/0.04583/0.05%（片coreなら倍）。クォータニオン積16乗算・12加減算/stepに加えexp/正規化、ログ、画像追跡、OS、競合、センサ通信、履歴再生は別。実時間/target ABI未測定。現変更はホスト試験のみ、本番追加CPU/RAM 0。基本方針、既存firmware、CI、履歴容量変更なし。

## 一次資料
- M5Stack公称仕様（240MHz dual core、BMI270、カメラ最大30fps） https://docs.m5stack.com/ja/core/AtomS3R-CAM
- Mahony, Hamel, Pflimlin (2008), SO(3)の低負荷姿勢observer・bias推定の背景（大学公開抄録・書誌） https://doi.org/10.1109/TAC.2008.923738
- Forster et al., On-Manifold Preintegration（相対積分とbias感度の背景、原著抄録） https://arxiv.org/abs/1512.02363
- 既存短時間3D比較 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/058890844f0ef80abc8027a530b033c12512fdf8/research/081_clone_observable_nees.md
- 136 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51914052729

次: 既存clone EKFの実C++回帰を長時間・共通乱数付きに拡張し、同じIMU基準と比較。相対観測遅延/共有frame相関/回転に対するbias感度J/並進外乱を段階的に追加し、bias-only候補と直接姿勢補正を比較する。実機未接続、実画像・CPU/RAM・本番統合未検証。
