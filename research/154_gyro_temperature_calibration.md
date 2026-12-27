# 154: BMI270温度取得経路と静止温度係数の独立評価

2026-12-27 JST。開始main dbad85c3033683fbea4a7c1c09a8874a6d41e9c7。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、003、153本文・試験、platformio.iniを確認。基本方針・本番・CI不変。

## 問い
153の温度予算追加はcoverage改善なし。今回は温度を直接gyro rateから補正する候補と、低頻度温度取得の妥当性・無効値経路を検討。長時間3D融合への統合ではなく固定姿勢・固定軸の単独バイアス積分モデル。

## 原典・採用版ソース
- Bosch BMI270 datasheet BST-BMI270-DS000-08 rev1.6 (2026-03), pp.15,31,86: https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf
- Bosch 製品仕様 https://www.bosch-sensortec.com/en/products/motion-sensors/imus/bmi270 : gyro TCO ±0.02 dps/K。個体・軸の係数や最悪保証と扱わない。
- platformio.ini固定 M5Unified SHA 8108bfad04a20ff4e57c0751f62dd6fdf6b137a6 の実ファイル監査:
  - https://github.com/m5stack/M5Unified/blob/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6/src/utility/imu/BMI270_Class.cpp (55,84,93,156–168行)
  - https://github.com/m5stack/M5Unified/blob/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6/src/utility/IMU_Class.cpp (444–448,512–522行)
  - https://github.com/m5stack/M5Unified/blob/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6/src/utility/IMU_Class.hpp (109行)

0x22/0x23を2B read、符号付き16bit little endian、T=23+raw/512 degC、0x8000は無効。gyro normal/adv_power_save=0なら10ms±12%更新、その他モードでは1.28sの場合あり。既存beginはpower save disable、温度有効化の書き込みあり。実機readback必要。M5.Imu.getTemp(float*)は明示呼出しでgetTempAdcを通じ2B読出し、変換してtrueを返すがraw==0x8000の検査なし。通信成功だけでは有効温度を意味しない（無効値が-41Cに変換）。getImuDataの温度更新はコメントアウト。採用版を変えず単一IMU所有タスクでgetTemp成功かつ有限かつT!=-41を最低限検査、実機運用範囲も別判定。低レベルrawなら0x8000を直接棄却。read start/endとepochを保持し、新しい時刻のみ更新する。同じ温度値でも正常な場合あり。通信成功時刻は厳密な生成時刻ではない。gyro停止/再初期化時は無効化する。

## 合成実験
200Hz、60s、64 paired seeds/条件（41001..41064 個体、51001..51064 校正、61001..61064 起動、71001..71064 評価）。固定姿勢で真角速度0、角度誤差は3軸積分ベクトルnorm（SO(3)誤差ではない）。固定bias（軸ごと約0.15 dps標準偏差相当）と符号ランダムの温度係数 [1,-.5,.75]*0.02 dps/K。校正は25/35/45Cで各400標本（2s）、真静止、独立白色近似雑音0.09 dps。各plateau平均と切片付きOLSで3軸温度係数を同定。起動時25Cで別400標本のbias平均。評価の温度は線形変化、10Hz量子化温度保持（内部更新遅れ・熱ヒステリシスなし）。候補は rate - bootBias - fittedSlope*(T_hold-25)。理想係数列も比較（非線形・係数変化は補償しない）。補正前後に同じ評価ノイズ。校正汚染は45Cでx軸0.1 dps定常回転混入。非線形はx軸0.0005 dps/K²、係数変化は評価時1.5倍。dropoutは20–40sの温度読出し全無効、最後の補正を保持しage>0.25sをstaleとする。staleは信頼不可フラグ、保持による有効保証なし。実温度係数や外乱の測定ではない。

V8実行: 448試行、5376000評価標本、537600校正標本、179200起動標本、907検査 PASS。同seedの再利用を含む計算数であり独立個体数ではない。再現: node tests/gyro_temperature_calibration_model.js (Node CLI未実行)。最初の試験でstale件数期待値を誤ったため、最終正常読出し19.9s、age>0.25sとなる20.155sから39.995sの3969件へ修正し再実行。

| 条件 | 無温度補正 終端RMSE deg | 同定補正 終端RMSE deg | 理想線形係数 終端RMSE deg | 補正最大誤差RMSE deg | stale標本% | 係数誤差RMSE dps/K |
|---|---:|---:|---:|---:|---:|---:|---:|
| nominal20 | 16.137 | 0.561 | 0.479 | 0.563 | 0.000 | 0.00055 |
| extrap40 | 32.287 | 0.790 | 0.479 | 0.790 | 0.000 | 0.00055 |
| cool20 | 16.186 | 0.607 | 0.479 | 0.608 | 0.000 | 0.00055 |
| nonlinear20 | 16.267 | 3.972 | 4.054 | 3.972 | 0.000 | 0.00055 |
| changedSlope20 | 24.211 | 8.123 | 8.067 | 8.123 | 0.000 | 0.00055 |
| badCalibration20 | 16.137 | 3.112 | 0.479 | 3.112 | 0.000 | 0.00518 |
| dropout20 | 16.137 | 1.907 | 0.479 | 1.937 | 33.075 | 0.00055 |

通常20Kでは補正有効。一方、非線形、係数変化、校正中の回転、欠測では残差増加。温度単独でbiasを観測できない。冷却側と40Kは学習域外のストレス試験であり線形結果を保証扱いしない。実装では温度範囲外/期限切れを通知し、係数の利用可能範囲を記録。実環境では熱履歴・電源・PCB応力・実bias random walk・動的スケール誤差・温度計誤差・加速度biasを別評価。視覚bias補正と温度補正を二重適用しない（bias stateを温度モデルからの残差として定義、校正変更時のepochと状態再整合が必要）。

## 資源・期限
003の400kHzモデルで2B register read=9*(3+2)=45 clocks=112.5us。10/100/200Hzはそれぞれ0.1125/1.125/2.25% bus占有（START/STOP/ドライバ/待ち/伸長除外）。10Hzを候補とし200Hz IMUループに毎回追加しない。正常更新最大11.2ms+100ms保持の理想age=111.2ms（ホスト待ちなし）。20K/60s線形なら最大保持由来単軸温度差0.0371K、係数0.02ならrate誤差0.000741 dps、60s一方向の保守積分0.0445deg。温度10Hzで差分1・乗算3、gyro200Hzでsub3。float係数3/基準温度1/補正3/最新温度1=32B、uint64 timestamp8B、flags/epoch等8Bの48B設計値。追加画像・生標本バッファ0B。温度更新50cycles×10Hz、rate補正20cycles×200Hz仮定で4500cycles/s、240MHz片core0.001875%、全体0.0009375%。通信待機、ドライバ、ロック、タスク、ログ除外。実測なし。校正はPCで行い、温度・gyro・既知静止ラベル・加熱冷却/日別区分をログ化し、走行や温度サイクル単位で独立評価。

## 次回
温度取得のsingle owner/epoch/鮮度と残差bias統合、3D長時間の温度補正（153比較）・視覚欠測、温度変化なし/過補正反例、窓欠測/再試行、同一C++比較。温度モデル採用保留。実温度、実機・実画像・実CPU、C++、CI未検証。
