# 012: 実機診断への非同期IMU統合と明示静止初期化
2026-12-21 JST。開始時main 342ce0884e7915f4de659c0adfec0f49687a8025。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、011、Tilt/AsyncTilt、main、CI、platformio.iniを確認。目標値・基準フィルタ変更なし。

## 問い
実機診断で旧方式と非同期方式を同一ファームから比較できるか。静止初期化を無条件に行わず、明示操作と観測品質チェックを設ける。

## 実装・使用手順
- src/main.cpp: 起動は旧baseline。USBシリアル115200（既存設定）で b は基準フィルタをreset、c は物理的に静止したことを操作者が確認してから送信。collecting→async、失敗はfault。自動再初期化・Yawの勝手なゼロ化をしない。再試行はc。診断用候補値であり制御利用を保証しない。
- include/rest_window.hpp: ジャイロ/加速度の更新フラグを個別に使用。両方の最初の観測から2秒以上、gyro100/accel50以上、コマンドから最大3秒、gyro間隔20ms/accel40ms以下、各サンプルgyroノルム3deg/s以下・accel 0.9..1.1g。3軸の分散和平方根上限はgyro0.2deg/s、accel0.02g。残留gyro平均をbiasとして使用し、平均加速度から初期姿勢を求める。すべて比較用の暫定閾値で、データによる最適化なし。最新gyroイベントで初期化し、その実時刻を使用する。
- asyncモードはgyroとaccelを独立に受理し、実gyro鮮度20ms超でfault。欠測での無制限予測や自動再校正なし。出力ログにmode, starts/ready/faults累積、mask/受理数、最大経過時間、メモリを追加。校正中のサンプル数はaccepted_g/aに含めない。区間をまたぐモード切替時には各モードの計数が混在するので比較から除外。旧Tilt/AsyncTiltは変更せず。1ms delayポーリングと1秒ログは暫定のまま。
- host読取開始/終了の中点は近似時刻であり、センサ時刻ではない。getImuDataやログ出力はフィルタ経過時間の外にある。経過時間はCPU active時間ではない。freshはgyro鮮度と計算有効性であって、重力観測の有無や姿勢の精度を保証しない。特に校正時に許すaccel間隔40msはTiltの補正間隔上限20msより緩いので、実機で両者の周期・受理率を確認し、後続で品質・観測鮮度を別指標にする。

## 検証
前回CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50699473009 のhost/firmware両ジョブ成功を確認（今回の統合前）。
今回コードコミット 6651e4f0a9fa844c5a46f98162b26027dae5b2a6 のCI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50706671610 、host job 156467638628 の実ログ取得。C++11 -O2 -Wall -Wextra -Werrorでtilt_host、async_imu_host、rest_window_hostが全PASS。200Hz gyro/100Hz accelの位相0..9ms、初期重力方向30度、一定0.5deg/s残留バイアス。全10位相で準備完了、重力方向の成分誤差1e-6未満、bias誤差1e-7rad/s未満、初期化後の鮮度境界確認。4deg/s回転、1.2g、欠測、タイムアウト、重複時刻、交互±1deg/sの分散大を拒否。2deg/sの一定Yaw回転が静止条件をすり抜ける反例もテストで確認（実際には回転しているのにbiasとして採用）。実機未接続。
PC sizeof: Tilt 56B、AsyncTilt 104B、RestWindow 88B。比較用に旧Tiltも保持するため追加オブジェクト192B、モード・ログ変数/アラインメント/スタック等は別。単独async+校正オブジェクトなら192B対旧56B（差136B）。校正はO(1)メモリ、履歴不要。1観測当たりWelfordの3除算・3積和程度とノルム検査（コンパイラ最適化・制御/その他別）。400/200Hzを仮定すると600観測/秒、1観測20us CPU active仮定なら12ms/s=2コア全体0.6%（校正中のみ、計測値ではない）。通常時はRestMeanを更新しない。2deg/sの誤biasは静止後60秒で理論120degのYaw誤差になり得るので自動静止判定とは呼ばない。
追記: 今回のESP32ジョブ156467638931も成功（上記CI、2026-12-21 JST）。実ログ: RAM 22,328/327,680B (6.8%)、Flash 500,021/3,342,336B (15.0%)、ビルド57.96秒。010の初回ビルド比+208B RAM、+8,240B Flash（静的リンク結果、実行時ピークRAMやCPUではない）。実機書き込み、CPU active、センサODR、磁気/カメラ、姿勢精度、実機ABI、通信併用は未確認。

## 一次資料
- M5Unified固定コミット https://github.com/m5stack/M5Unified/tree/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6 （010の監査継承）。
- M5Stack IMU API https://docs.m5stack.com/en/arduino/m5unified/imu_class : updateの独立マスク、getImuData、setCalibration(0,0,0)は自動補正停止であり既存オフセット消去ではない。
- ESP-IDF 4.4 ESP Timer https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html : 起動後のマイクロ秒時刻。センサ内部時刻とは別。

次回: 統合ビルド成功を前提に、実gyro/accel観測鮮度・出力周期の独立計測を追加し、欠測/シリアル遅延を評価。次にカメラ単独/共有取得の基準実装へ進む。基本方針は変更しない。
