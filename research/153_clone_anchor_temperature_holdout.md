# 153: 固定済み分離予算の新規seed・温度ランプ評価

2026-12-27 JST。開始main 14342e03c58f01b1cef6ab548ee4fc7b7d141033。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、152本文・試験を確認。基本方針・本番・CI不変。

## 問い
152で繰り返し参照した評価seedを使わず、固定済み予算の性能を比較する。時変gyro biasの温度相当外乱も導入し、温度依存の追加予算が信頼性と利用可能時間に何をもたらすかを検証する。姿勢推定器自体は変えない。

## 方法
152の3D quaternion合成モデル（60s/200Hz、人工視覚10Hz/10ms遅延、45s外部静止宣言、100標本窓、clean/outageの同seedペア）を複製。152の表に記載された係数を3桁から保守側に0.001ずつ丸め固定: joint-wide 2.787, joint-adaptive 5.231, split-fixed 5.280, split-adaptive 5.231, ct 3.881。厳密な未丸め係数とは微差がある。今回再学習・再校正なし。新規seed範囲31001..38016（詳細はコード）。同じモデル構造なので実環境のblind testではない。

温度: 60sで0→20/40 Kの線形上昇を仮定し、gyro biasに0.02 deg/s/K × deltaT × [1,-0.5,0.75]（seedのbitで軸符号反転）を追加。Bosch公開TCO値を尺度の参考としただけで、温度履歴・軸係数・PCB熱・実機センサ個体の測定ではない。元のgyro雑音やbias random walkも152と同様（BMI270実測値ではない）。温度候補はsplit-fixedにH=sqrt(3)*0.02*積分(deltaT dt)を加える。受理resetでH=0。初期温度基準を維持し、実機での温度取得や温度係数の同定はしない。Hは直接温度起因rateの三軸normを保守的に積算する仮定で、視覚bias補助による効果や他誤差まで保証するものではない。温度は合成真値。欠測・遅延・温度測定誤差は未検証。

## V8合成結果
416走行、4992000 IMU step、24960 periodic state checks。温度ゼロでのsplit-fixedとの完全一致、追加予算のcoverage/利用可の単調性、reset時H=0、有限性の検査 PASS。再現: node tests/clone_anchor_temperature_holdout_model.js（Node CLI未実行）。

| 条件 | 方式 | 全時刻適合ペア | 全体利用可% | reset後利用可% | 利用可時予算超過/標本 | 利用可時真tilt>8deg標本 |
|---|---|---:|---:|---:|---:|---:|
| nominal | joint-wide | 48/48 | 18.892 | 37.787 | 0/217632 | 0 |
| nominal | joint-adaptive | 48/48 | 9.133 | 25.858 | 0/105216 | 0 |
| nominal | split-fixed | 48/48 | 12.233 | 34.788 | 0/140928 | 0 |
| nominal | split-adaptive | 48/48 | 12.317 | 34.855 | 0/141888 | 0 |
| nominal | split-fixed-thermal | 48/48 | 12.233 | 34.788 | 0/140928 | 0 |
| bias2 | joint-wide | 12/24 | 18.892 | 37.787 | 17136/108816 | 8460 |
| bias2 | joint-adaptive | 23/24 | 9.133 | 25.858 | 0/52608 | 0 |
| bias2 | split-fixed | 20/24 | 12.233 | 34.788 | 112/70464 | 74 |
| bias2 | split-adaptive | 20/24 | 12.317 | 34.855 | 160/70944 | 106 |
| bias2 | split-fixed-thermal | 20/24 | 12.233 | 34.788 | 112/70464 | 74 |
| correlated | joint-wide | 24/24 | 18.892 | 37.787 | 0/108816 | 0 |
| correlated | joint-adaptive | 24/24 | 9.130 | 25.843 | 0/52586 | 0 |
| correlated | split-fixed | 24/24 | 12.233 | 34.788 | 0/70464 | 0 |
| correlated | split-adaptive | 24/24 | 12.311 | 34.833 | 0/70912 | 0 |
| correlated | split-fixed-thermal | 24/24 | 12.233 | 34.788 | 0/70464 | 0 |
| rho99 | joint-wide | 24/24 | 18.892 | 37.787 | 0/108816 | 0 |
| rho99 | joint-adaptive | 22/24 | 9.133 | 25.858 | 90/52608 | 0 |
| rho99 | split-fixed | 22/24 | 12.233 | 34.788 | 109/70464 | 0 |
| rho99 | split-adaptive | 22/24 | 12.317 | 34.855 | 117/70944 | 0 |
| rho99 | split-fixed-thermal | 22/24 | 12.233 | 34.788 | 109/70464 | 0 |
| warm20 | joint-wide | 24/24 | 18.892 | 37.787 | 0/108816 | 0 |
| warm20 | joint-adaptive | 24/24 | 9.133 | 25.858 | 0/52608 | 0 |
| warm20 | split-fixed | 24/24 | 12.233 | 34.788 | 0/70464 | 0 |
| warm20 | split-adaptive | 24/24 | 12.317 | 34.855 | 0/70944 | 0 |
| warm20 | split-fixed-thermal | 24/24 | 9.617 | 24.459 | 0/55392 | 0 |
| warm40 | joint-wide | 24/24 | 18.892 | 37.787 | 0/108816 | 0 |
| warm40 | joint-adaptive | 24/24 | 9.133 | 25.858 | 0/52608 | 0 |
| warm40 | split-fixed | 24/24 | 12.233 | 34.788 | 0/70464 | 0 |
| warm40 | split-adaptive | 24/24 | 12.317 | 34.855 | 0/70944 | 0 |
| warm40 | split-fixed-thermal | 24/24 | 8.200 | 18.927 | 0/47232 | 0 |
| warm20rho99 | joint-wide | 24/24 | 18.892 | 37.787 | 0/108816 | 0 |
| warm20rho99 | joint-adaptive | 16/24 | 9.133 | 25.858 | 597/52608 | 0 |
| warm20rho99 | split-fixed | 16/24 | 12.233 | 34.788 | 771/70464 | 0 |
| warm20rho99 | split-adaptive | 16/24 | 12.317 | 34.855 | 802/70944 | 0 |
| warm20rho99 | split-fixed-thermal | 16/24 | 9.617 | 24.459 | 546/55392 | 0 |
| falseStatic | joint-wide | 0/16 | 18.892 | 37.787 | 36288/72544 | 36288 |
| falseStatic | joint-adaptive | 0/16 | 9.133 | 25.858 | 24832/35072 | 24832 |
| falseStatic | split-fixed | 0/16 | 12.233 | 34.788 | 33408/46976 | 33408 |
| falseStatic | split-adaptive | 0/16 | 12.317 | 34.855 | 33472/47296 | 33472 |
| falseStatic | split-fixed-thermal | 0/16 | 12.233 | 34.788 | 33408/46976 | 33408 |

## 考察
- 新seed通常: joint-wide 48/48, split-fixed 48/48, split-adaptive 48/48。利用可 18.892 / 12.233 / 12.317%。適応処理の採否はcoverageだけで決めない。
- rho=.99: split-fixed 22/24, split-adaptive 22/24。温度項は相関雑音や誤静止を解決しない。
- +20K: split-fixed 24/24→温度追加 24/24、利用可 12.233→9.617%。+40K: 24/24→24/24、利用可 12.233→8.200%。相関併発では 16/24→16/24。予算を拡大する方式は姿勢誤差そのものを改善しない。
- 20K/60sの線形上昇は単軸で終端0.4deg/s・積分12deg、三軸の保守的追加項は20.785deg（resetなしの場合）。温度係数補正と残差の予算化を別にする方が有望。温度が大きい場合の追加項は実利用を過度に拒否し得る。
- 全時刻適合はペア単位、利用可はB<=8degの標本比。利用可中の真tilt>8degを別列にした。標本の時系列相関のため標本数を独立試行数としない。校正済み分布と異なる条件の保証なし。実機の温度・視覚・真値が必要。

## 資源
split-fixedへの温度積分のみ追加ならfloat 3個（温度基準、最新温度、積分）12B＋温度鮮度時刻8B程度、計20Bの設計値（padding/driver除外）。追加画像・生標本バッファ0B。温度取得は10Hz候補、200Hzで保持値を積分。追加50cycles/step仮定で0.208us/step、片core0.00417%、2core全体0.00208%（240MHz）。温度取得I2C、OS、ログ、他処理を含まない。CPU/メモリ実測なし。温度を読めない場合は未観測として通知し、温度項ゼロを信頼根拠にしない。

## 一次資料・別件仕様注意
- Bosch BMI270 https://www.bosch-sensortec.com/en/products/motion-sensors/imus/bmi270 （gyro TCO ±0.02 dps/K、公開仕様。今回の温度履歴の根拠ではない）
- OpenVINS https://docs.openvins.com/gs-calibration.html （静止ログ・Allan varianceによるnoise/random walk推定）
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual-core、BMI270+BMM150のC126-CAM）
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM_AI_Chatbot （2026-12-18のK147-CAM-V1BはBMM150削除と記載。単体C126-CAM全機種に適用されるとは確認できない。地磁気任意、実機SKU/ID確認を維持）
- 152基準 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/14342e03c58f01b1cef6ab548ee4fc7b7d141033/tests/clone_anchor_split_budget_model.js

## 次回
温度取得/鮮度・欠測の実装調査、温度係数補正の同定データと独立評価、窓欠測/epoch/retry、主姿勢への統合・同一C++比較を進める。今回の温度予算案は採用確定せず、実画像・C++・実機・実CPU未検証。
