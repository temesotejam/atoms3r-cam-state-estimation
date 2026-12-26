# 140: 共有frame長時間C++結果と同一gyro重力基準の追加

2026-12-26 JST。開始main d52fee1e39576d0bfc81591c20aabc49c0fccca5。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、137/139、実長時間回帰、src/main.cpp、include/tilt.hpp、async_imu.hpp、clone_atomic_propagation.hppを確認。問い: 画像相関条件で実clone EKFの精度・bias整合性はどう変わるか、同一gyroを使った重力付き基準をどう公平に追加するか。

## 139 CIの実結果（PC C++、合成センサ）
run 51932937712 全24 jobs success、host job 160565864376、2026-12-26T10:12:16Zのログ。8 seed、各60秒、200Hz、画像遅延10ms、5条件480000評価step。独立pairと共有frameの周辺角度分散は一次近似で同じ。真値初期姿勢、加速度/磁気補正なし。全条件gyro-only RMSE 23.707246deg。
| 画像Hz | 雑音 | trajectory RMSE deg | final RMSE deg | bias norm RMSE deg/s | final bias NEES | 報告bias norm SD deg/s | accepted |
|---:|---|---:|---:|---:|---:|---:|---:|
|5|独立|23.707246|36.434571|1.4207714|4.1010378|1.2151725|0|
|10|独立|3.6201365|3.4517272|.2020872|2.5091476|.22097163|4792|
|20|独立|3.6463192|2.8526645|.26803299|2.713001|.28185678|9592|
|10|共有|1.3543434|1.5404171|.11135376|.7618432|.22097173|4792|
|20|共有|2.0463641|2.1311371|.12963296|.63460383|.28185701|9592|

全条件skip/invalid=0。共有モデルでは独立よりtrajectory RMSEが10Hzで62.59%、20Hzで43.88%減。報告共分散のbias traceはほぼ不変だが実誤差は小さく、3次元bias NEES平均が名目3より下がる（この合成条件では保守的方向）。8 seedの記述統計であり有意差・全状態の整合性・実画像での相関符号・実機性能を保証しない。共有観測が現実に必ず良いという意味ではない。相関をfilterに追加する判断は保留。5Hzは140ms制約で更新なし。

## 140 新しい同一gyro回帰
tests/clone_long_noise_host.cpp に実Tilt（本番診断で使用している同期・固定bias P型）とtest-only適応重力PI（137と同じkp=1.5, ki=.08, bias norm .2rad/s cap、伝播と重力補正を分けるので137の数値実装とは同一でない）を追加。両者のq=identity, bias=0で初期化。Tiltは既定kp=2。静止校正を行ったAsyncTiltとは別比較であり、初期biasを真値で与えない。加速度は独立RNGで各軸0.015gの雑音、body-to-world qからworld +Zの観測を生成。既存のgyro/vision RNG、clone EKF、140ms制約、5条件は変更しない。

同じ加速度雑音を使うcleanと20<t<=30秒にworld +X方向0.25gの見かけ加速度を加えたstressを用意。純水平0.25gは方向をatan(.25)=14.036degずらすがノルムsqrt(1+.25²)=1.030776g（3.08%増）にすぎず、既存0.9～1.1gゲートを無雑音なら通る。方向の信頼性はノルムだけでは保証できない。この外乱は加速度観測にだけ加える。並進による実画像の視差・視覚回転誤推定は再現していないため、stressで理想視覚を使うcloneとの優劣を実環境に一般化しない。

同一gyro列・同一accel列の確認として、5画像条件すべての基準集計の完全一致をassert。全時間、20～30秒、30～60秒、最終、最大角誤差と加速度採用回数を報告。8 seed×12000 step×4基準=384000独自比較更新、同じ基準を各画像条件で再計算するため計1920000基準更新（ホスト試験設計値）。実Tiltのcorrectionsとの一致も検査。ゲインは探索用で未最適化、真値初期姿勢は全方式同一、絶対Yaw観測なし。視覚補正付き重力PI/軽量bias候補への接続は次段階。既存CIジョブに含まれるためworkflow変更なし。

code commit f23b7b86f40c097c5767e654160f3d5a395353bb、run 51939533427 は確認時点queued。新C++試験のビルド・実行未確認。既存CI結果と区別。

## 資源・一次資料
- 今回はhost試験変更のみ、本番追加CPU/RAM/画像buffer 0。
- 適応PI候補の最小状態はq 16B + bias 12B =28B、診断counter等は別。1 gyro予測と1 gravity補正/標本なら200Hzで計400 quaternion更新/s。各更新1000cyclesを仮定すれば400k cycles/s、240MHz×2全体0.0833%（片core 0.1667%）。重力正規化、cross、bias clamp、ゲート、OS、I2Cを含まない部分試算。実際のTilt Euler stepとPI多項式回転のcycleは同一とは限らない。
- 既存cloneの最大共分散12×12 floatは576B、その他nominal/scratch別。RAM/CPUの同条件実測、画像追跡を含むPareto比較が必要。
- 139 CI host log: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51932937712/job/160565864376
- 140 CI: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51939533427
- 既存Tilt: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d52fee1e39576d0bfc81591c20aabc49c0fccca5/include/tilt.hpp
- Mahony, Hamel, Pflimlin (2008), SO(3) observer/bias推定の原著書誌・著者抄録: https://doi.org/10.1109/TAC.2008.923738 ; https://researchportalplus.anu.edu.au/en/publications/nonlinear-complementary-filters-on-the-special-orthogonal-group/
- M5Stack公称仕様: https://docs.m5stack.com/en/core/AtomS3R-CAM
- 再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -ffp-contract=off -Iinclude tests/clone_long_noise_host.cpp -o /tmp/clone_long_noise_host && /tmp/clone_long_noise_host

次: 140 CIで実Tilt/PI比較取得。137軽量bias補助を同一gyro/accel/vision条件と遅延契約に接続し、視覚回転の並進・外れ値条件を追加。実機・カメラ共有・CPU/stack未検証。基本方針/本番firmware変更なし。
