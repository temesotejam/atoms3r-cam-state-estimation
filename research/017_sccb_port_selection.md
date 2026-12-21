# 017: SCCBポート指定の落とし穴と独立ポート0診断
2026-12-21 JST。開始時main 0c6a65d8c5d43b125f02edbd80fb04e84640a938。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、014、016、camera_diagnostic.cpp、main.cpp、platformio.ini、CIを確認。基本方針・IMU基準は変更なし。

## 016のCI実結果
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50733542703
4ジョブ成功。hostログ（job 156552698628）: shared_camera_pool PASS size=184 ticket=24 frame=24 random=100000 stalled=0/300,300/300。sizeofはx86ホスト。逐次操作の検証であり並列ロック/PSRAM/実機検証ではない。

## 問い: sccb_i2c_port=0だけで本当にI2C0を使うか
結論: 現在のコードでは保証されず、固定SDKのデフォルトはむしろI2C1。016の「port0指定なので分離可能」という見立てを訂正。
- Arduino ESP32 2.0.16固定版 54927338eb6ae00a67aba53b7f44747cf2dfd0d2: https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/sdkconfig#L2106-L2110 に CONFIG_SCCB_HARDWARE_I2C_PORT1=y、PORT0無効、100kHz。
- 同固定版ヘッダ https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/include/esp32-camera/driver/include/esp_camera.h : sccb_i2c_portはpin_sccb_sda=-1で既存バスを使う場合の指定。
- 調査対象の固定esp32-camera 823cf9d4056e47a926a095d9f7a3a250a9ee99cd https://github.com/espressif/esp32-camera/blob/823cf9d4056e47a926a095d9f7a3a250a9ee99cd/driver/esp_camera.c#L195-L200 : SDAが-1以外ならSCCB_Init、-1ならSCCB_Use_Port。同 https://github.com/espressif/esp32-camera/blob/823cf9d4056e47a926a095d9f7a3a250a9ee99cd/driver/sccb.c#L41-L94 : Initはコンパイル時デフォルトを使用し所有、Use_Portは既存ポートを借用しDeinitは借用ポートを削除しない。Arduino同梱バイナリの正確なesp32-cameraコミットは未同定。SDK設定/ヘッダと別版ソースからの強い推定であり実機確認は必須。
- M5Unified固定版 https://github.com/m5stack/M5Unified/blob/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6/src/M5Unified.cpp#L1609-L1645 : AtomS3RCam内蔵はI2C1、外部はI2C0をsetPort。#L2624-L2652 の外部RTC/IMUを有効化するとEx_I2C.begin()。同版 M5Unified.hpp では external_rtc/external_imu のデフォルトfalse。M5.beginの機種判定でカメラピン操作がある点は016参照。外部I2C操作を禁止すること、M5.beginを先に済ませることが併用の前提。
- https://github.com/espressif/esp32-camera/issues/718 はArduino 3.1.1でSDA=-1時の初期化失敗報告（2025-01-21）、原因確定なし。今回の2.0.16に直接適用できず、借用経路の実機確認を省略しない。

## 実装
src/camera_diagnostic.cppにASE_CAMERA_EXTERNAL_SCCB=1時のみ、アプリがI2C0をSDA12/SCL9・100kHz・内部pullupで初期化し、pin_sccb_sda/scl=-1, sccb_i2c_port=0で借用を指定する診断経路を追加。既存camera-y8/yuvはデフォルト経路の対照。新規camera-y8-port0環境をCIに追加。ログで経路、初期化失敗、センサPID、フレーム形式・FPS・待ち/コピー/保持時間・メモリを記録。M5/IMUなしの比較でまず切り分ける。初期化失敗時は再起動まで停止し、部分初期化済みカメラの状態を仮定してI2Cを削除しない。成功後の異常終了はカメラdeinit成功時のみアプリ所有バスを削除。外部センサを同じI2C0で利用しない。再初期化/一般化した停止APIは未実装。
コードコミット 7505d648bea6c92922ab69fb9c3edd8b01db2258、環境 844c556fc5e32cf413417ba4aa600d46202e283e、CI 9852bbdad1d26a95afe67e4d6c60469e489bfce7。新規CI結果未確認。

## 定量考察と試験
| 構成 | IMU | SCCB | 判定 |
|---|---|---|---|
| 旧診断を単純統合 | I2C1 | デフォルトI2C1と推定 | GPIO再割当/レジスタ/ドライバ競合のリスク |
| 明示借用 | I2C1 | I2C0 | 独立可能性、外部I2C禁止 |
100kHzのSCCBでアドレス/レジスタ/データの3バイト送信は27クロック=270us（START/STOP、待ち、CPU時間除外）。仮にIMU側で100回/s直列待ちが発生すると27ms/sのバス占有に相当、これはCPU負荷ではない。実際の運用ではレジスタ設定頻度は未測定で、DVP画像転送はI2Cを使わない。独立バス化はフレーム画素演算を増やさない。追加のI2Cドライバ実行時ヒープ・スタック・初期化時間は実測対象、精度向上はまだ主張しない。
実機でまずcamera-y8とcamera-y8-port0を同条件比較しPID・連続60秒FPS・不正長・欠測・空きヒープ・最大取得待ちを記録。成功後のみM5.begin先行のIMU併用へ進む。IMU100Hz出力欠落、最大gap、画像10Hz目標、各コアCPU余力を比較する。SDKの既存バス借用経路が失敗する場合は固定ドライバのソースビルドまたは別SDK設定を検討し、無根拠にポート再設定しない。
次回: 新規CI確認、共通ロックとPSRAM共有プールの独立診断、明示ポート0とM5初期化を組み合わせた計測ファームの準備。実機未接続。今回の優先順位はバス競合の解消候補の切り分けで、画像運動推定の実装は未着手。
