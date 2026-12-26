# 149: 3D長時間アンカーの窓再整列と初期項/age項の分離

2026-12-27 JST。開始main 988312897320701eed619529143dc225beb624cc。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、147/148本文と試験を確認。方針・本番・CIは変更しない。

## 問い・再現
148の100標本再整列を147の3D長時間アンカーに接続し、初期項を小さくした予算が走行単位coverageを保ちつつ利用時間を増やせるか。実画像/主姿勢/Yawは対象外。 `node tests/clone_anchor_window_budget_model.js`（V8 JS doubleで関数を実行、Node CLI未実行）。336走行、4032000 IMU step、20162検査PASS。147の60s/200Hz/10Hz共有frame雑音・10ms遅延・clean/outage同一seedペア、gyro/bias/外乱を継承。初期姿勢は真値と同じ。45sで外部の信頼宣言+fresh lowを仮定。100点（k=8901..9000、先頭末尾495ms）を推定anchorで共通座標へ変換し、逐次sum3とsumSqを積算して末端bodyへ戻す。norm 0.9..1.1g、3軸合計標準偏差<=0.04g。比較は単一標本(147)、窓+従来予算、窓+縮小初期項。全方式同一gyro/視覚bias補助、窓前の姿勢は同一。窓棄却時は再設定せず予算を保持。窓は静止区間内に限るが真のgyro雑音/バイアスを積分。真値で輸送しない。

予算 B=b0+age積算（fresh 0.33deg/s、古い視覚0.58deg/s）。起動b0=1deg全方式、reset後はsingle/window=1deg、windowSplit=0.25deg（事前固定の探索値、実機保証なし）。resetが成功した時だけageをゼロにする。40校正seedペア1001..1040の全時刻最大 e/B を方式別に並べ、rank 39 の係数で校正。nominal独立64ペア2001..2064、bias2 32ペア3001..3032、相関雑音AR(1) rho=.95 16ペア4001..4016、falseStatic 16ペア5001..5016（窓中のみ世界座標水平0.25gを加え外部宣言と視差lowを誤って許可）を固定。評価で係数を再調整しない。falseStaticは視覚回転の合成生成に並進影響なしという反例モデル。両条件同時全時刻coverageはペア単位、利用可は予算<=8deg、利用時超過は真tilt>予算、reset後はk>=9000、reset RMSEは採用時のみ。係数 2.3376069 / 2.2825241 / 2.2825241。singleは147の係数2.3376069と評価62/64を再現。

## 結果（合成）
| 条件 | 方式 | 両条件全時刻coverage | 利用可 % | reset後利用可 % | 利用時超過/利用点 | reset RMSE deg | reset採用/5deg超 |
|---|---|---:|---:|---:|---:|---:|---:|
| nominal | single | 62/64 | 24.475 | 48.950 | 100/375936 | 1.2623 | 128/0 |
| nominal | window | 64/64 | 25.308 | 50.616 | 0/388736 | 0.1301 | 128/0 |
| nominal | windowSplit | 64/64 | 29.092 | 65.745 | 0/446848 | 0.1301 | 128/0 |
| bias2 | single | 17/32 | 24.475 | 48.950 | 26934/187968 | 1.0890 | 64/0 |
| bias2 | window | 17/32 | 25.308 | 50.616 | 29122/194368 | 0.1504 | 64/0 |
| bias2 | windowSplit | 17/32 | 29.092 | 65.745 | 29122/223424 | 0.1504 | 64/0 |
| correlated | single | 15/16 | 24.475 | 48.950 | 574/93984 | 1.0590 | 32/0 |
| correlated | window | 15/16 | 25.308 | 50.616 | 806/97184 | 0.7244 | 32/0 |
| correlated | windowSplit | 6/16 | 29.092 | 65.745 | 2336/111712 | 0.7244 | 32/0 |
| falseStatic | single | 0/16 | 24.475 | 48.950 | 47008/93984 | 13.7820 | 32/32 |
| falseStatic | window | 0/16 | 25.308 | 50.616 | 48608/97184 | 14.0574 | 32/32 |
| falseStatic | windowSplit | 0/16 | 29.092 | 65.745 | 63136/111712 | 14.0574 | 32/32 |

通常条件のreset RMSEは 1.2623→0.1301deg、窓＋初期項縮小の利用可は 29.092%（single 24.475%、窓従来予算 25.308%）。窓採用でも持続並進は消えない。初期項縮小が常に有効ではなく、全時刻scoreの最大が初期誤差やbiasに左右される。校正係数と幅・coverage・可用性を一体で評価し、分布変更時の結果を明示する。split conformalは走行ペアが交換可能な場合の周辺保証であって、決定的seedや実機の物理的上界、利用時の条件付き保証ではない。固定0.25degは本番へ採用しない。

## 資源と限界
窓は既存anchor姿勢を再利用し、float sum3/sumSq、count/epoch uint32、開始/最終時刻uint64で40B（ABI別、既存姿勢再利用前提、148の独立基準quat込み56B）。標本・画像追加バッファ0B。q回転は最適化式で約18乗算（実装により異なる）と加減算、norm二乗・積算を追加。200Hz・仮に300cycles/標本なら1.25us/標本、片core 0.025%、240MHz×2core全体0.0125%（窓中のみ、同期・末端align・本体・ドライバを除外）。予算の初期値選択はreset時のみ、校正はホスト。取得待ち約0.5s、通常姿勢出力を停止しない設計。実機未接続、C++/FP32/実画像/実CPU/stack未検証。窓欠測/epoch変更、外部信頼判定の真偽、再試行、視差ID接続、主姿勢のRMSEは次回以降。

## 一次資料
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual-core）。
- Angelopoulos & Bates, Conformal Prediction: A Gentle Introduction, https://doi.org/10.1561/2200000101 / https://arxiv.org/abs/2107.07511
- OpenVINS開発者の静止判定と視差の限界 https://docs.openvins.com/update-zerovelocity.html 、初期化 https://docs.openvins.com/namespaceov__init.html
- 147/148固定参照 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/988312897320701eed619529143dc225beb624cc/tests/clone_anchor_budget_calibration_model.js と https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/988312897320701eed619529143dc225beb624cc/tests/clone_anchor_window_alignment_model.js 。外部コード転載なし。

## 次回
予算縮小の失敗を初期項とage/bias項に分解し、相関雑音・falseStatic・欠測の拒否/再試行契約を検証。主姿勢への統合と同一C++比較、145視差連続投影、実機計測。基本方針維持。
