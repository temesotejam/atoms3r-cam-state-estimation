# 011: 非同期IMUの独立受理と静止初期化のホスト基準
2026-12-21 JST。基準main 54af798ce013935377e1a175cd51ca50bbff03de。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、010、tilt.hpp、main.cpp、既存回帰、CIを確認。目標変更なし。基準Tiltと実機診断main.cppは変更しない。

## 問い
同時マスクを要求せず、実ジャイロの鮮度を偽装することなく独立の加速度補正ができるか。前回の10位相モデルをC++で検証する。

## 実装
include/async_imu.hpp: Tiltを包むAsyncTilt。時刻順に処理し、前回の実gyroをゼロ次ホールドして必要な時刻まで予測。加速度のみの時刻にも予測後に補正。各観測の重複、逆順を棄却し、実gyroから20ms超で停止、明示resetが必要。仮想予測で実gyro時刻を更新しない。同じ時刻の異種イベントは許容。最初の加速度は補正間隔設定のみ。遅延再伝播は未実装。現在はホスト観測時刻を仮定し、実サンプル時刻ではない。
gravity_initial: 静止時の正の重力観測(g単位)を世界+Zへ回す最短回転。逆さ姿勢の特異点を明示処理、絶対Yawは未観測。RestMean: Welfordの逐次平均と3軸の分散和、既知静止区間の残留gyroバイアス推定用。自動静止判定、期間/最小サンプル数/分散閾値、センサ物理範囲チェックは呼出側に未実装。定速回転・定加速度は分散だけでは検出できず、重力ノルムゲートも静止を証明しない。M5Unified/NVSによる既補正後の残留値として扱い、二重補正を避ける必要がある。

## ホスト試験
tests/async_imu_host.cpp。g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/async_imu_host.cpp -o /tmp/async_imu_host && /tmp/async_imu_host と同等のローカル試験（取得したTiltと同内容のコピー、追加ファイルを使用）でPASS。
仮定: gyro200Hz、accel100Hz、位相0..9ms、1秒、初期Roll20度、静止・理想観測、kp=2。全10位相で99補正/100観測（最初は間隔設定）、残留Roll 2.73467度。旧同時マスク方式は2位相でのみ補正機会あり、残り8位相では0。これは実機の欠落率ではない。
初期重力方向: XZ平面の-180..180度（361条件）の方向一致誤差各成分1e-6未満、完全逆さ・無重力も試験。任意3次元の姿勢精度を実証したわけではない。
理想的な一定0.5deg/sのバイアスを200観測で平均、同値を10秒入力してq.zの絶対値1e-7未満を確認（雑音・温度変化なし）。90deg/sのYawを1秒、非同期加速度を併用した試験、重複・逆順・20ms境界・欠測からのresetを確認。
PC sizeof: AsyncTilt 104B、Tilt 56B、RestMean 20B（2センサ用に40B）。動的確保・履歴なし。ESP32 ABI・スタックは未確認。追加予測は最大で加速度イベント数、200Hz・1回20us CPU activeと仮定すると2コア全体0.2ポイントの追加負荷。実測ではない。ホールド誤差は角加速度一定で1区間0.5*alpha*dt^2、alpha=1000deg/s^2・dt=5msなら0.0125度（局所、累積・センサ遅延別）。

## 原典
- Mahony, Hamel, Pflimlin (2008), https://doi.org/10.1109/TAC.2008.923738 、著者所属大学の公開抄録 https://researchportalplus.anu.edu.au/en/publications/nonlinear-complementary-filters-on-the-special-orthogonal-group/ : 組込み用相補フィルタとバイアス推定の背景。今回のラッパーは論文の完全実装ではない。
- Bosch BMI270公式製品ページ https://www.bosch-sensortec.com/en/products/motion-sensors/imus/bmi270 : 公称ゼロレートオフセット±0.5dps、温度係数±0.02dps/K。個体の実測値ではない。
- M5Unified固定版のマスク・校正の監査は010参照。

次回: CIへの回帰追加結果を確認し、既存診断mainに切替可能な独立イベント処理と明示静止初期化を統合。実機ビルドと実機データ取得を区別し、静止判定と出力鮮度/観測品質の設計を詰める。カメラ・NNはまだ未統合。
