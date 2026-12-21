# 019: カメラ・IMU独立タスク診断
2026-12-21 JST。開始時main 4ca0fe2640b0c753d1712d213a36ea9cc90d8f08。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、018、src/main.cpp、src/camera_diagnostic.cpp、platformio.ini、CIを確認。基本方針は変更しない。

## 018の実行結果（CI・ホスト）
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50749857763
6/6ジョブsuccess。ホストログ: locked_camera_pool PASS size=240 stalled=300/300 stress=2000 reads=4202。readsはスケジューリング依存の観測回数で精度やFPSではない。shared診断の静的RAM 23,556B、Flash 326,685B。実行時PSRAM、動的スタック、カメラ実動作を含まない。
ログ: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50749857763/job/156604060903
ビルド: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50749857763/job/156604060901

## 問い
カメラ取得待ちが数十msまたはタイムアウトまで伸びても、100Hz姿勢候補の出力を別タスクで続けられる構成を、既存の単独診断を残したまま構築できるか。独立化は時間的分離の候補で、ハードリアルタイム保証ではない。

## 原典確認
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM : カメラ電源GPIO18 Low、SCCB G12/G9、BMI270 G45/G0。公式ESPHome例 https://docs.m5stack.com/en/homeassistant/cameras/atoms3r_cam は500ms待機。
- M5Unified固定版 https://github.com/m5stack/M5Unified/blob/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6/src/M5Unified.cpp : 機種判定でG18/G9/G12/G21操作、内部I2Cはbegin、外部はsetPort、external_imu/rtc有効時に外部I2Cをbegin。M5.beginを先に完了し外部センサを無効とする。別アプリもWire/Ex_I2Cを使用しない。
- Arduino 2.0.16 https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/cores/esp32/main.cpp : Arduino loopTaskはpriority 1、ARDUINO_RUNNING_CORE。https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/sdkconfig : CONFIG_ARDUINO_RUNNING_CORE=1、CONFIG_FREERTOS_HZ=1000、CONFIG_CAMERA_CORE0=y、SCCB既定1。実際のloop coreを開始時にも確認する。
- ESP-IDF v4.4.7 https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/freertos-smp.html : pinned taskのcoreとstack単位B。コピーや待機を排他区間内で実行しない。
- esp32-camera調査対象固定版 https://github.com/espressif/esp32-camera/blob/823cf9d4056e47a926a095d9f7a3a250a9ee99cd/driver/esp_camera.c : FB_GET_TIMEOUT=4000/portTICK_PERIOD_MS、cam_takeに渡す。Arduino同梱バイナリと同一コミットとは未確認。

## 実装
新env imu-camera-y8-shared。従来main.cppのloopTaskをcore1でそのまま実行。M5.begin完了・IMU有効・core1を確認してcamera taskをcore0、priority1、stack8192Bで一度作成。失敗時は作成状態をログ。カメラタスクは単一生産者としてSCCB0初期化・取得・PSRAM4枚共有・返却・従来の2順次プローブを担当。初期化失敗時は再起動まで待機し、IMU側からカメラを待たない。停止/再初期化や別画像利用タスクは未実装。既存の単独envとアルゴリズムを維持。従来IMU timingログの末尾が文字通りのバックスラッシュnだったため改行へ修正。combined時だけ各タスクcore、stack HWM、camera前回ログ時間を追加。既存の観測鮮度・欠落・最大gap・メモリ診断を併用。
コード対象コミット 1cfcd970d8a2614793a6be10ea7362801649db8d。https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50758289648 は記録時queued（新規ビルド未確認）。

## 定量考察（理論/仮定）
100Hz=10ms周期。単一loopでカメラ待ちが33.3msなら約3.3周期、100msなら10周期、4秒タイムアウトなら400周期分の出力機会に相当（位相と復帰処理で欠落数は変化）。別coreではこの直接待ち依存を除去するが、USBログの共有ロック、割込、キャッシュ/PSRAM、ドライバ、スケジューラによる干渉は残る。delay(1)も期限保証ではない。例えば10ms周期に20msの共通ログ停止が起きれば約2周期分の遅れ候補となる。壁時計の処理時間をCPU稼働時間と同一視しない。
新規タスクstack予約8192B（動的RAM、追加内蔵64KiB初期予算の12.5%、TCB/driver/DMAは別）。共有画像4*19200=76800B=75KiB PSRAM、driver1枚込み93.75KiB論理容量。30fpsかつ10cycle/B仮定のコピー0.8ms/frameはcore0の2.4%、2core全体1.2%。前回と同じコピー数であり独立化による追加CPU負荷は未測定。姿勢フィルタと画像観測を変更していないため推定精度向上は主張しない。

## 実機試験案
同一クロック/USB接続、60秒、初期5秒除外、物理静止確認後cで校正。単独atoms3r-cam、単独camera-y8-shared、combinedを比較。pub/interval、pub_fresh、pub_skipped、pub_gap_max、raw_g/used_g/used_a_age、camera valid/interval、publish失敗、driver_age、最大wait/copy/hold、内蔵/PSRAM最小空き、stack HWM、ログ壁時計を収集。カメラ初期化失敗・取得停止時にIMUの欠落を独立確認。暫定目標100Hz、画像10Hz、2core全体30%以下は維持。ただし今回のファームはCPU絶対空き時間を測っていないため30%合否は不可。USBログの並行出力により行混在・ブロックがありうる。次回はCI確認、単一ログ所有者/有界メトリクス受け渡しとコア別idle差分または余力プローブを検討、その後画像追跡基準へ。実機未接続・実機未検証。
