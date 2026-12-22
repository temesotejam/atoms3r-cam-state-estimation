# 051: コア別固定需要・期限達成率プローブ
2026-12-23 JST。開始main 2ea5616a2caae80b238997009a7a8de853904afe。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、050、020、main.cpp、camera_diagnostic.cpp、diagnostic_log、platformio、CIを確認。050 CI run 51120174984 全14 job success（host/ESP32 build、実機ではない）。

## 問いと設計
同じカメラを他のアプリに共有するため、推定器の壁時計時間ではなく、追加アプリが所定の仕事を期限内に実行できるか測る。固定SDKではruntime stats無効（020）。既存カメラ・patch・loggerはcore0 priority1、IMUはArduino loop core1。新しい独立比較env imu-cpu-probe（IMU+queued log）と imu-camera-y8-robust-map-probe（既存robust+probe）を追加。各coreにpriority1の同一probeを固定、10ms周期/期限、16 chunks/job、256 unsigned xorshift iterations/chunk。チェックサムをログに出力し処理消去を防ぐ。期限前にだけchunkを開始、終了後に期限判定、必ず1 tick以上block。プリエンプションによるwall time上限は保証しない。遅延時は最新slotだけ実行、過去slotをskipとして計上し追いつきburstなし。jobはontime+miss、予定slotの達成率はontime/(jobs+skipped)。chunksは期限内外の実行済み仕事（途中まで含む）。windowは終了時に更新、長い中断は復帰後の窓に計上。起動時刻はcore別、厳密同時窓ではない。優先度1なので同優先度の既存処理と競合し、idle率や無侵襲のCPU余力ではない。core別作成結果・tick・stack HWMをログ。combined launchはcamera task作成成功のみで初期化成功ではないためcamera_ready/FPS/patchログを必ず確認。片側作成失敗・ログdropのある試行は無効。

## 定量評価（理論・仮定）
100 jobs/s/core、4096 iterations/job=409600 iterations/s/core。1 iterationを8～20 cyclesと仮定すると1 job 32768～81920 cycles、240MHzで0.1365～0.3413ms、1coreで1.37～3.41%、同時2coreでも全体1.37～3.41%。時計読出し、log、scheduler、メモリ競合は別。命令サイクル仮定は実測でない。stack予約4096B×2=8192B（8KiB、64KiB初期RAM目標の12.5%）、TCB・loggerの既存/追加分・ABI実測は別。追加画像0B。100Hzで全件成功ならこの固定需要に耐えたことのみ分かる。例えば100予定slot、jobs=90、miss=5、skipped=10なら85%達成、実行jobだけでは94.44%と過大。1kHz制御の期限・余力上限・浮動小数点/PSRAM負荷はこの整数100Hzプローブでは保証しない。

## 検証と手順
ホストg++ C++11 -O2 -Wall -Wextra -Werror および ASan/UBSanで9 assert（境界、遅延skip、長時間停止、再claim抑止、4096反復checksum）PASS。対象blob header 31acf6c459a6a650b4c5c6fdd045b09b178ae728 / test 8ae8fd390ab28d950dfb14249315a4decb2f8f3d。ESP32 task/タイマ/実機は未検証。新規CIにhostと2環境を追加。実機では同じ電源/クロック/USB/照明/運動で既存robustとprobe付robust、IMU probeを各60秒以上、起動・校正期間除外、cコマンドで静止校正後asyncを確認。core別on-time/予定slot、chunks/s、max response、IMU pub_skipped/gyro gap、camera valid FPS/patch候補、queue_drop、stack/内蔵RAMを比較。窓の累積は同じ時間帯で行う。未測定の絶対CPU余力は報告しない。次はCI、1kHz負荷のtick/タイマ通知設計、同じ画像を読むclient1負荷、事前二重利用回避。基本方針・既存推定・既存envは変更しない。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html （core affinity、stack bytes、優先度、2026-12-23確認）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html （64bit us clock、callback遅延、2026-12-23確認）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、2026-12-23確認）
- https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/sdkconfig （020の固定SDK監査参照）
