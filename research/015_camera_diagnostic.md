# 015: 旧Arduinoのカメラ対応監査と単独取得診断
2026-12-21 JST。開始時main 2860a56de1fab4591131a9ca752276716fa2a4d1。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、002、014、platformio.ini、src/main.cpp、CIを確認。既存IMUコード・基本方針・目標値は変更しない。

## 問いと原典
Arduino ESP32 2.0.16のESP32-S3バンドルでGC0308を試すためのAPI・設定は揃っているか。画像取得とPSRAMコピーのコストを実測可能にする。
- Arduino ESP32 2.0.16のコミット 54927338eb6ae00a67aba53b7f44747cf2dfd0d2 の [sdkconfig](https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/sdkconfig) には CONFIG_GC0308_SUPPORT=y、CONFIG_CAMERA_CORE0=y、CONFIG_CAMERA_TASK_STACK_SIZE=2048、CONFIG_CAMERA_DMA_BUFFER_SIZE_MAX=32768、CAMERA_CONVERTER無効。公式タグの設定であり、実際のPIO配布バイナリとの完全同一性は未確認。
- [esp_camera.h](https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/include/esp32-camera/driver/include/esp_camera.h) に pin_sccb_sda/scl、fb_location、grab_mode、timestamp が存在。ヘッダはtimestampを起動以来の最初のDMAバッファ時刻と定義。[sensor.h](https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/include/esp32-camera/driver/include/sensor.h) に GC0308_PID=0x9b、FRAMESIZE_QQVGA、PIXFORMAT_GRAYSCALE/YUV422。
- [M5Stack公式仕様](https://docs.m5stack.com/en/core/AtomS3R-CAM)、[公式ピン定義](https://github.com/m5stack/M5AtomS3/blob/main/examples/Basics/camera/camera_pins.h)、[公式Arduino例](https://github.com/m5stack/M5AtomS3/blob/main/examples/Basics/camera/camera.ino) を参照。M5AtomS3 main参照時SHA 8accfe68d45ac8b31580e3067a0ecedfbf2d49c7。GPIO18 low、500ms待ち、XCLK20MHz、SCCB12/9、D0..7=3,42,46,48,4,17,11,13、VSYNC10/HREF14/PCLK40。公式例はRGB565/QVGA/2枚であり今回のY8/YUV422を保証しない。
- 002の新しいesp32-cameraのネイティブY8経路を旧版にそのまま適用しない。バンドルlibesp32-camera.aの由来コミット、旧版GC0308 set_pixformatとDMA経路の実装は未特定。Y8が1B/pxの出力になるかを実機で比較する必要がある。

## 実装
既存atoms3r-cam環境をdefault_envsに維持し、camera-y8 / camera-yuvを追加。src/camera_diagnostic.cppはIMU・Wi-Fiなしの独立ファーム。初期比較はQQVGA、fb_count=1、WHEN_EMPTY、PSRAM、20MHz。起動時にPIDと初期化エラーを明示。1枚分の固定PSRAMコピーを起動時に確保し、形式・寸法・長さを厳格検証、コピー後ただちにドライバ返却する。1秒以上の窓ごとにvalid/invalid/missing、実窓長、取得待ち/コピー/返却までの最大wall時間、連続正常取得間隔、driver timestamp異常数と最大age、内蔵RAM/PSRAM空き・最低空き・最大連続領域を出力。画像や画素値は出力・保存しない。timestamp正常は推定の利用許可ではなく診断のみ。stride不明は拒否、画素内容/鮮度/露光時刻は未検証。取得はブロッキングなのでこの単独loopをIMUへ統合しない。
CIに2環境の独立matrixと純粋C++フレーム契約回帰を追加。ホスト回帰は寸法・形式・null・長さ過不足を両形式で試す。今回コミット時点ではCI結果未確認。別タスク化・共有所有権C++実装は次段階とする。

## 理論予算と判断
| QQVGA | 1枚payload | driver1+copy1 | 30fps追加コピー読み+書き | 4共有+driver1 |
|---|---:|---:|---:|---:|
| Y8 | 19,200B | 38,400B | 1.152MB/s | 96,000B |
| YUV422 | 38,400B | 76,800B | 2.304MB/s | 192,000B |
論理容量でDMA中間領域、スタック、メタデータ、整列、実際のバス転送を除外。コピーを仮に10 cycles/B、240MHz、30fpsとするとY8 0.8ms/枚、2コア合計1.2%、YUV 1.6ms/枚、2.4%。実測CPU時間ではなく、取得待ち時間をCPU使用時間とみなさない。10fpsならそれぞれ0.4%、0.8%。画質差、YUV輝度配列、追跡精度は未検証。Y8が利用できても他アプリの色要件があればYUV422が候補。
実機手順: pio run -e camera-y8 / camera-yuv、対象機にのみ書込み、115200で同じ照明・被写体を各30秒以上測定。初期1秒は別集計。valid合計/実経過時間、invalid/missing、最大gap、copy/hold、内部/外部空き、初期化エラー、PIDを比較。Y8失敗時に無条件で設定を切り替えず、旧版のソース/バイナリを確認。次にRGB565を対照に追加する候補。CI成功とカメラ実機動作は別。
次の課題: CIログ確認・修正、共有プールC++回帰（不正解放/世代/予約取消/2利用者停止）、独立カメラタスクとIMUのI2Cポート競合調査。実機未接続。
