# 147: アンカー誤差予算の走行単位校正と分布変化

2026-12-27 JST。開始main 36ea2a394ccff201421ad5c3a3746a14d32f7cde。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、146の本文とJSを確認。方針・本番・CIを変更しない。

## 問い
146の予算を単なる経験的鮮度指標から統計的に評価した傾斜誤差の予測幅にできるか。隣接200Hz標本の強い依存を避け、60s走行単位の最大誤差比を用いる。可用性と分布変化を同時に評価する。

## 方法と再現
V8 JS doubleで実行（Node CLIは未実行）。`node tests/clone_anchor_budget_calibration_model.js`。146のアンカーのみを抽出、主姿勢の重力補正・姿勢RMSEは今回評価しない。200Hz、60s、10Hz共有frame雑音視覚bias補助、10ms遅延、45sで正しい外部静止宣言+fresh lowを仮定して単一加速度標本で再整列。cleanとrampOutage(0.25g ramp、10..40s視覚欠測)の同一seedペアを使用。並進による画像誤差は未モデル化。予算Bは1degから0.33/0.58deg/sで増加、再設定時1deg、146と同一。誤差eは真値に対するアンカーの重力方向角度のみ（Yawや主姿勢全体ではない）。seed 1..8のcleanでB<=8の57,944点・超過12,975点を厳密再現。
- 校正seed 1001..1040（40ペア）、固定独立評価seed 2001..2064（64ペア）、分布変更seed 3001..3032（32ペア、初期gyro bias各軸の尺度0.012→0.024rad/s、他は固定）。計288走行、3,456,000 IMU step。乱数は146の決定的xorshift、独立したseed区間だが実データの交換可能性を証明しない。
- seedごとに2条件全時刻の最大 e/B をscoreにする。split conformalのrank ceil((40+1)*0.95)=39、昇順39番目を係数cとして固定。予測幅cB、利用条件cB<=8deg。校正最大2.4061797、c=2.3376069。条件を未来に知る必要のない共通係数。評価データで係数を再調整しない。
- 60s全標本のcoverage、同一seedの両条件全標本が幅内の割合、利用可能標本割合、利用時だけの超過割合を分けて報告。全時刻同時coverageの理論的95%は校正・新しい走行ペアが交換可能な場合の周辺的保証であり、個々の時刻・利用判定条件付き保証・物理的最大誤差ではない。実機分布や決定的seedに対する保証を主張しない。

## 結果（V8合成）
| 条件 | 全時刻coverage seed数 生→校正 | 点coverage % 生→校正 | 利用可 % 生→校正 | 利用時超過 % 生→校正 |
|---|---:|---:|---:|---:|
| nominal clean | 11/64→62/64 | 90.604→99.9935 | 60.358→24.475 | 14.948→0.0266 |
| nominal outage | 11/64→62/64 | 91.297→99.9935 | 52.417→24.475 | 15.924→0.0266 |
| biasShift clean | 1/32→17/32 | 67.054→93.150 | 60.358→24.475 | 36.792→14.329 |
| biasShift outage | 1/32→17/32 | 69.066→94.035 | 52.417→24.475 | 34.026→14.329 |

両条件同時coverageはnominal 62/64=96.875%、shift 17/32=53.125%。nominal cleanの利用時超過は69,290/463,552→50/187,968、shift cleanは85,274/231,776→13,467/93,984。nominalでも2走行で失敗し最大score2.50766、shiftは4.20458。校正後に許可する点は早期と45s再設定直後に限られるため、欠測あり/なしの利用可能数および超過数が一致する（この固定運動・再設定時刻の結果であり欠測に無関係という意味ではない）。初期bias尺度2倍でcoverage崩壊。点ごとの高coverageを安全保証と解釈しない。

8deg判定は生予算B<=3.4223degに相当。視覚fresh時の単純近似では(8/c-1)/0.33≈7.34s、従来約21.2sに比べ短く、信頼性と重力補正可用性のtradeoff。係数の一律増加では初期化直後の誤差と長時間driftを同時に扱うため保守的になる。次は複数標本再整列で初期誤差を減らし、age・欠測・温度に応じた予算を独立走行で校正する。bias変化の診断、出力のdegraded/unknown表示も必要。

## 資源と実装判断
係数をFlash定数とすれば追加持続RAM 0B、可変設定ならfloat 4B（alignment等別）。追加は200Hzで乗算1回（または閾値を事前計算すれば既存比較の閾値のみ変更）。10cycles/更新を仮定すると240MHz片core 0.0417us、2core全体0.000417%。画像バッファ追加0B。offline校正配列はホストのみ。計算負荷は仮定であり実機測定値ではない。校正を本番採用せず、重力補正停止による主姿勢精度悪化も今後測定する。

## 一次資料
- Angelopoulos & Bates, *A Gentle Introduction to Conformal Prediction and Distribution-Free Uncertainty Quantification*, https://arxiv.org/abs/2107.07511 (走行単位scoreは本研究の設計)。
- OpenVINS開発者によるNEES/consistency評価 https://docs.openvins.com/eval-metrics.html 、ソース https://github.com/rpng/open_vins/blob/master/docs/eval-metric.dox (可変参照、commit未固定)。NEESと今回の経験的幅は別。
- M5Stack公式仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM
- 146固定参照 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/36ea2a394ccff201421ad5c3a3746a14d32f7cde/tests/clone_anchor_budget_veto_model.js
外部コード転載なし。146内部ヘルパー再利用。試験ソースcommit afb9fa3822475d7cdb38ddf5fec00c7f733d4d58、blob 1fbcf07a0c5854ac970076ed1d8811c21ac5ce23。

## 次回
複数標本の重力再整列で初期誤差と誤静止宣言のtradeoffを評価、予算の初期項/age項を分離し独立seedで校正、bias温度変化・欠測検出、145連続投影と証拠鮮度/epochの接続、同一C++比較と実機CPU/RAM/stack計測。基本方針維持。
