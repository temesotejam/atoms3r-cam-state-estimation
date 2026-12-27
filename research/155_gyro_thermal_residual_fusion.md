# 155: 温度補正と視覚残差biasの3D統合・二重補正反例

2026-12-27 JST。開始main dfeb8800f795c10e99c845ff3e9f760f96790fdc。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、137/141/154、154試験を確認。基本方針・本番・CIは変更しない。

## 問いと状態契約
154の固定姿勢モデルから、任意軸の非可換回転と低頻度相対視覚観測へ進む。gyro測定を w_m=w_true+b_T(T)+b_r+noise と置く。温度モデルは起動基準温度との差分のみ、b_r は起動時biasを含む温度モデルからの残差。予測と画像相対積分は必ず同じ補正済みrate w_m-b_T-b_r を使用する。rawから推定した総biasをb_rとして保持すると温度分が二重に引かれる。起動biasを別途もう一度引かない。モデル変更時は同時刻の b_r_new=b_r_old+b_T_old-b_T_new で総補正を保存する（瞬時の代数恒等式のみ検査、履歴・共分散・遅延観測の再整合ではない）。通常の温度更新は物理biasの予測変化なので、このrebaseを毎回行わない。校正epoch変更時には旧観測・旧積分を跨がせない設計候補。

温度のI2C取得は単一IMU所有者に集約する案。旧epoch、非有限、時刻逆行、-41C sentinel、探索用範囲0..70C外を拒否。raw値取得可能なら0x8000を直接棄却。値が同じでも新しい正常読出しは許可。age>250msでstale、最後の値を保持するが品質フラグを失効させる。0..70Cはセンサ内部温度用の試験閾値で製品動作範囲や校正保証ではない。受信時刻と温度生成時刻は別。実owner、epoch切替、stale時の利用制限、replayは未実装。

## 合成比較
試験 tests/gyro_thermal_residual_fusion_model.js (commit 9a5a5134ab7b7d7b5e6e585f5d6a14cd37d148ef)。V8実行 320走行、3,840,000 step、19,847 checks PASS。Node CLI未実行。再現: node tests/gyro_thermal_residual_fusion_model.js。
60s/200Hz、16 seed (85001..85016 個体、86001..86016 gyro、87001..87016 視覚)、body-to-world quaternion右積・正規化、3軸のsin/cos真値回転、初期姿勢既知、初期bias SD .15dps、起動bias推定誤差 SD .03dps、gyro雑音 SD .09dps、xorshift32の12一様和による正規近似。温度係数各軸の大きさ [1,.5,.75]*.02dps/K、符号ランダム、同定誤差 SD .0005dps/K（154の実同定を再実行したわけではない）。25Cから20K線形上昇、10Hz温度保持・1/512K量子化。wrong_slopeは真係数のみ1.5倍。20–40sの温度欠測は最終値保持、20–40sの視覚欠測はpairだけ棄却し次の短pairを取得できる仮定。両者同時欠測は未試験。視覚は真値姿勢への共有frame右摂動SD .25/sqrt(2)deg/軸、10Hz相対回転、10ms遅延、最初の画像はseed。r=Log(Delta_v^-1 Delta_g)、残差norm<=5degで b_hat+=(1-exp(-.1/8))*r/.1、更新は到着時点から。r/Tのbias感度近似、積分中のbias更新・遅延補償は省略。重力・磁気・並進・実画像なし（温度と視覚biasの相互作用に限定）。全方式で共通seedと運動を再利用。RMSEはseed×時刻のSO3 geodesic角度、finalは60s、gapは20–40s。

| 条件 | 視覚のみ RMSE | 温度のみ RMSE | 残差統合 RMSE | 二重補正 RMSE | 残差統合 final |
|---|---:|---:|---:|---:|---:|
| nominal | 1.315 | 1.242 | .398 | 3.189 | .477 |
| vision_gap | 2.266 | 1.242 | .541 | 2.313 | .797 |
| temp_gap | 1.315 | 1.438 | .508 | 2.604 | .623 |
| wrong_slope | 1.927 | 2.480 | .743 | 2.607 | 1.173 |
| constant | .391 | 1.218 | .391 | .391 | .464 |

通常終端RMSEは視覚のみ2.181deg、温度のみ2.000deg、残差統合.477deg、二重補正6.945deg。通常の残差統合は視覚単独よりtrajectory RMSE約69.8%低下。温度一定時は三つの視覚方式が数値一致し、温度補正が不要な条件での基準対照になる。温度欠測のstaleは3969/12000標本/走行（33.075%）；精度が良いことはstale出力の利用許可を意味しない。視覚欠測中の残差統合RMSE .504deg対視覚のみ1.655deg。通常16本で採用9568、未到着16、欠測0、棄却0。視覚欠測は採用6368/欠測3200/未到着16。閾値や時定数は探索設定、外れ値や並進時のゲート有効性は評価していない。既存clone EKF・PI・アンカーの実C++との同一条件比較ではない。絶対yaw観測もない。

## 資源と実装案
154の温度状態48B（float係数/基準/補正/最新温度、timestamp、flags/epoch等）をそのまま候補とし、既存視覚biasの3 floatを残差として再定義すれば追加bias状態0B。既存相対積分を再利用できる場合、追加画像・履歴バッファ0B（epoch metadataや既存historyの表現変更、ABI、stackは別途）。追加温度計算50cycles×10Hzとrate補正20cycles×200Hzの仮定で4500cycles/s、240MHz片core .001875%、全体 .0009375%。400kHz I2Cの45clock/読出し×10Hz=.1125%の理想bus占有率。既存視覚bias方式の追加積分と画像処理は137/141参照、今回の差分に含まない。実機CPU/RAM/待ち時間/競合は未測定。本番差分0。

## 原典
- M5Stack仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM
- Bosch BMI270製品仕様 https://www.bosch-sensortec.com/en/products/motion-sensors/imus/bmi270 （公称gyro TCO ±.02dps/K、個体の保証上限とは扱わない）
- OpenVINS IMU測定式・bias state・事前校正の背景 https://docs.openvins.com/propagation.html
- 154の固定M5Unifiedソース https://github.com/m5stack/M5Unified/blob/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6/src/utility/IMU_Class.cpp （今回は154の監査結果を再利用）
- 141遅延付き共有frame試験 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/dfeb8800f795c10e99c845ff3e9f760f96790fdc/research/141_clone_delayed_bias_gravity.md

## 次回
温度補正済みgyro履歴を単一ownerで固定し、遅延replayが現在温度を過去に再適用しない契約を検証。校正変更時のepoch、欠測・復旧、温度/視覚同時欠測、実C++比較を優先。今回の候補は採用保留。実画像・実温度・実機・実時間・CI未検証。
