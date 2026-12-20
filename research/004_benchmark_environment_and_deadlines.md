# 004: 計測環境固定と平均CPU負荷に隠れる期限超過
2026-12-21 JST / Phase 0
基準 main tree: aa8d362be25d428c3b833ae8b7d78858604c5398（取得APIの報告値）。
README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、003を確認。実機未接続。今回の問い: Arduinoの標準バイナリでCPU余力を正しく測れるか。基本方針変更なし。

## 原典確認（2026-12-21）
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM : PlatformIO espressif32@6.7.0、esp32-s3-devkitc-1、Arduino、qio_opi、PSRAM有効、USB CDC。公式のM5Unified Git URLは版未固定。
- https://github.com/platformio/platform-espressif32/blob/v6.7.0/platform.json (blob e425a7defc083f60af3efb5850b3878de587c968): Arduinoパッケージ ~3.20016.0、Xtensa S3 toolchain 8.4.0+2021r2-patch5、単独ESP-IDF ~3.50201.0（代替 ~3.40407.0）。Arduinoと単独IDFでは標準版が異なる。Arduino 2.0.16系を第一候補とし、実際に解決したパッケージの一覧を保存する。
- https://github.com/espressif/arduino-esp32/blob/2.0.16/tools/sdk/esp32s3/qio_opi/include/sdkconfig.h (blob 9bcf112022f2bb88b879f7af553118b20f4e3b2a): Octal PSRAM 80MHz、FreeRTOS 1000Hz。TRACE_FACILITY、GENERATE_RUN_TIME_STATS、ESP_TIMER_PROFILING、ESP_TIMER_SUPPORTS_ISR_DISPATCH_METHODの有効定義なし。汎用esp32s3/sdkconfig（blob 1bfeb870054948b0560bf993be2f0c5303783c64）はQuad指定なので実際に選ぶqio_opiヘッダと混同しない。標準Arduinoでタスク実行時間統計を当然使えると仮定しない。アプリ側の-DだけでプリコンパイルされたFreeRTOSを再構成できない。
- https://github.com/m5stack/M5Unified/blob/4a1c5343330f7d54cfab38302ebf98dc9ef6de0f/library.json (blob 4a6e4d53549c189abcdd69a1229d222cec84aa8f): 003の監査版は0.1.7、M5GFX >=0.1.5の範囲指定。監査版＝採用版ではない。M5Unified/M5GFXの両方を対応版に固定しBMI270/AtomS3R-CAM認識を確認するまで採用確定しない。
- ESP-IDF v4.4.7 API: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html ; https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos_additions.html ; https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html ; https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/mem_alloc.html
- API監査: uxTaskGetSystemStateにはtrace設定、実行時間にはrun-time stats設定が必要。vTaskGetRunTimeStatsはデバッグ用途で割込み抑制/整形の影響がある。esp_timer_get_timeは単調なus時刻（deep sleepで再起動）。タイマコールバックは通知に限定、I2Cや画像処理は別タスク。uxTaskGetStackHighWaterMarkはESP-IDFでbytesと説明される（類似APIには文書内単位不整合があるため実際の採用ヘッダ/実装と既知スタックで確認）。
- heap_caps_get_free_size、heap_caps_get_minimum_free_size、heap_caps_get_largest_free_block。内部8bit領域、PSRAM 8bit領域、DMA内部領域を個別測定し重複するcapabilityを加算しない。minimumは各領域の過去最小の合計で同時刻とは限らない。区間最小は別にサンプルし、短時間の変動を取り逃すと注記する。

## 環境の固定候補と計測方式
A: M5Stack公式に近いArduino / espressif32 6.7.0 / qio_opi。互換性基準。正確なArduinoパッケージ、M5Unified/M5GFX、同梱カメラドライバ版、PlatformIO Core、コンパイラ、Flash 8MB設定・partitionを実際のビルド時にロック/記録。ログレベルは計測時抑制、デバッグと比較。今回はビルドしていないためロック完了としない。
B: ESP-IDF（必要ならArduino componentを互換版で組み込む）でtrace+runtime stats有効の別プロファイル。1秒程度の固定窓でコアごとのidle task実行時間差を取得し、各コアのbusy=1-idle/窓時間、全体busy=(busy0+busy1)/2。カウンタ周回を処理し、ISRの帰属/周波数/計測自体の負荷を既知busyタスクで校正。A/Bの絶対性能を無条件に同一視しない。
Aのままではesp_timer_get_timeによる開始〜終了のwall timeと、追加アプリの期限達成率を優先する。I2C待ちや割込み、プリエンプションを含むwall timeをCPU active timeとして報告しない。アイドルhook呼出し回数も実行時間ではない。真のCPU使用率が未取得ならN/Aとする。クロック固定・同条件で短い演算カーネルのcycle countも比較候補（同一コア、周回、割込み影響を明記）。

## 思考実験・ホスト検証
[tests/periodic_deadline_model.js](../tests/periodic_deadline_model.js) を作成（コミット72a51a86e1ac5154bdf234776df29a7344d4d6e2）。JSエンジン上で同一関数・assertを実行し4ケース通過。node tests/periodic_deadline_model.js で再現可能（Node CLIそのものでは未実行）。単一ワーカー、周期1ms、実行コストをCPU active timeと仮定、プリエンプションなし、処理完了後は最新の期限到来済みスロットだけ処理、古いものはskip。有限1000スロット、終了時点まで計測。
| ケース | CPU全体（2コア） | 完了数 | 遅延完了 | skip | 全期限違反 | 最大応答 |
|---|---:|---:|---:|---:|---:|---:|
| 全て100us | 5.00% | 1000 | 0 | 0 | 0 | 100us |
| 500番目(0始まり)だけ3500us | 5.16% | 998 | 1 | 2 | 3 (0.3%) | 3500us |
平均負荷は0.16ポイント増えただけでも1kHz制御を3回分失う。遅延完了とskipを別々に数え、分母は予定スロット数とする。完了件数のみの分母では見逃す。期限ちょうど完了は成功。最後まで観測した場合と固定時間窓を途中で閉じた場合（未完了あり）を区別。これはセンサ精度や実機性能ではない。

## 計測ファームウェア設計
試験シーケンス: 起動時の版・周波数・PSRAM・ヒープ・実際のODR/CHIP_ID→ウォームアップ10s→各ケース60s×3（暫定）→低優先度で集計。モード: OSのみ、IMUのみ、カメラのみ、両方、両方+Wi-Fi、両方+追加画像処理、両方+1kHz模擬制御、全同時。160x120灰度と色共有を分ける。各1kHzスロットに予定release_us、start_us、finish_us、seq、skip、deadline_miss、freshness_us、queue_depth、validityを定義。遅延=finish-release、実行wall=finish-start、開始ジッタ=start-release。単なる周期通知数やセンサポーリング回数を成功数としない。
ホットパスでは固定配列/集計カウンタ、1秒ごとに所有者から別タスクへスナップショット。例えば遅延ヒストグラム100 bins×uint32 + overflow 1 =404B/系列（10us幅なら0〜999usを分類、上限超過はoverflowとしてp99がそこであれば>=1000usと報告、最大値は別保持）。10系列でも4040B＋集計メタデータ。1kHz×60秒×32Bの全ログは1.92MB。常時保存せず集計と異常前後の限定リングを基本にし、詳細ログは別試験。計測有無の差、ログ欠落、バッファ占有を報告する。推定器のメモリはOSのみとの差分と絶対残量の両方を記録。CPU余力70%という初期目標に加え模擬アプリのp99/最大応答、期限違反率、画像dropを評価する。
次回: ESP32-S3 SIMDのSAD・INT8 dot product候補を原典で確認し、演算/メモリアクセスの予算を立てる。採用ツールチェーン・同梱カメラの固定、実際のファームウェア実装とCI/実機試験は未完了。今回の判断は測定設計案であり目標仕様の変更ではない。
