# 023: C++11 3D回転射影と時刻付き姿勢履歴
2026-12-21 JST。開始時main c5e398d82b571b8c35c7378650a471f0b12de2a4。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、022、sparse_sad.hpp、tilt.hpp、async_imu.hpp、CIを確認。既存方針と目標は変更しない。

## 問い・原典
前回の純回転幾何を、既存Quat(w,x,y,z)と共通時計usで利用可能な固定容量C++11部品にできるか。OpenCV公式 https://docs.opencv.org/3.4.20/d9/dab/tutorial_homography.html （022で確認済み）および https://legacy-docs.opencv.org/4.x/d9/d0c/group__calib3d.html のピンホール・回転規約、ETH Kalibr https://github.com/ethz-asl/kalibr/wiki/Camera-IMU-calibration (2023-05-24更新) の外部・時間校正を参照。今回外部コードのコピーや新規依存はなし。現行プロジェクトのTilt/Quat規約を維持。

## 実装
include/rotation_prediction.hpp: q0,q1はIMU→世界、ciはIMU→カメラ。q=ci*conj(q1)*q0*conj(ci)からRを作り、ペアに対して一度だけH=K R K^-1を計算。各点は同じHを利用。8×8パッチの中心(x+3.5,y+3.5)を投影して左上へ丸める。後方/ほぼゼロ深度、非有限値、視野外パッチ、不正内部パラメータを拒否。探索窓全体の境界はsparseSadが確認する。歪み・並進・ローリングシャッターを未モデル化。内外部校正未取得。
RotationHistory<N>: 時刻単調増加の固定長リング、二分探索、同符号半球の正規化線形補間(NLERP)。範囲外の外挿を禁止。補間区間の間隔が呼出側maxGapを超過、または端点間の最短回転が30°超なら拒否。既知の不連続・推定器リセットでclearが必要。正確なサンプル時刻への問い合わせは補間不要なのでmaxGapを適用しない。したがって二時刻間に欠測があっても両端が正確な場合は検出しない。連続区間/epochの検証は統合時に必須。単一所有者の基準で、並列アクセスは呼出側で同期する。姿勢の状態時刻とセンサ鮮度・受理時刻は別物。ホスト読取時刻は真の撮像/IMU観測時刻ではない。

## ホスト試験（実行済み）
g++ Debian 14.2.0、C++11 -O2 -Wall -Wextra -Werror、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer。両方PASS。ホストではmainのtilt.hppのQuat/Vec3/normalize定義をそのまま抽出した最小ヘッダを用いた（完全な既存ヘッダとの統合はCIで確認）。コードのGit blobは実行ファイル元とmainの取得結果で一致: header c66c0ec120ea2ac37fe48d3af27270cbbe08ad1a, test cb378c3c29163e5ef69230f0f8a4e1e877dbf839。
- identity、Y軸回転符号、異なる軸の姿勢と外部回転、独立doubleベクトル回転参照: 3380点の最大ユークリッド誤差0.000040129px (fx145,fy140,cx79.5,cy59.5; 169姿勢組×20点)。合成座標の数値誤差であり実画像精度ではない。
- 720°/s相当、5ms間隔、25us刻み201点、NLERP対等速解析解: 最大0.000057445°。一定軸・等速・正確な端点を仮定。角加速度や推定誤差は含まない。
- 無効焦点、後方射影、視野外、欠落時刻、逆順/重複時刻、非有限/零Quat、符号反転、リング上書き、30°超、clearをassertで確認。
- x86-64ホストsizeof: RotationHistory<128> 3088B, RotationPrediction 40B。ESP32-S3のsizeof/スタック/CPU実測なし。CIに回帰追加。

## 資源予算（理論・仮定）
128サンプル×(uint64 8B+Quat 16B)=3072B論理記憶、管理領域はABI依存。200Hzで127区間=635ms、400Hzで317.5ms。実際の履歴保持時間は受理周期・欠測依存。16点のH投影は176乗算96加算16除算（逆数再利用）、H生成・境界・丸め・補間は別。128件の二分探索は最大7反復、各問い合わせで補間の正規化sqrt/除算が追加。仮に1点200cycle、H生成2000cycle、履歴問い合わせ500cycle×2なら合計6200cycle/枚、240MHz片コア0.02583ms、30Hzで2コア合計0.03875%。仮定であり実測でない。画像追跡・画像コピー・同期ロック等を含めない。追加の全画像バッファなし。128件は固定比較条件であり最終容量ではない。

## 次の課題
実CI、既存姿勢推定器の状態時刻とセンサ鮮度の明示、連続epochと最大欠測の判定、画像時刻に対する履歴問い合わせを同期付きで結合。前画像を保持せず16×64Bの参照パッチ保存と有界fallbackを検証。実機カメラ/IMU同期・実画像・外部校正・実CPU未検証。CPU余力プローブは保留。ファームウェア本体は未変更。
