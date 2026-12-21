# 020: 有界非同期診断ログとCPU余力計測の制約
2026-12-21 JST。開始時main b0eec52f692db57f8d9444b6e0558ed6736c2b0f。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、019、main.cpp、camera_diagnostic.cpp、platformio.ini、CIを確認。方針・目標値変更なし。

## 019 CI
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50758289648
7/7ジョブsuccess（host、IMU、camera 5環境、combinedを含む）。実機同時動作は未確認。

## 問いと原典
画像取得とIMUを別coreにした後、USB TX待ちが姿勢推定を止める経路を除けるか。
- 固定Arduino 2.0.16 HWCDC.cpp https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/cores/esp32/HWCDC.cpp : 40行 tx_timeout_ms=100、356–438行 availableForWrite/writeはtx_lock待ち、接続時のリングバッファ待ち・進捗時timeout再設定を持つ。100msはwrite全体の上限ではない。availableForWriteの事前確認も待つ可能性がある。504–534行 available/readはRXキュー参照と0 tick受信。既存のUSBモード1/CDC on bootを維持。
- 同版sdkconfig https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/sdkconfig : 1377–1378行 trace facility/runtime stats 無効。アプリ側のマクロ定義だけで事前ビルド済みFreeRTOSの構造体/APIを変更してはならない。
- ESP-IDF v4.4.7 https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/kconfig.html : runtime statsは設定依存、ESP timer 1MHz/32bitのオーバーフロー約4295秒。 https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html : raw task stats/formatting APIの制約。 https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/usb-serial-jtag-console.html : USB Serial/JTAGは固定機能。
 
## 実装とホスト検証
新規比較env imu-camera-y8-queued-log。既存envではASE_LOGF/ASE_LOGLNは従来Serial.printf/printlnを指す。新envのみ各生産者が固定768Bの改行付きレコードを整形し、8件の静的FreeRTOSキューへ0 tickで投入。満杯時は新規レコード破棄、format異常も破棄、累積カウンタはatomic。core0 priority1の専用TXタスク（stack4096B）だけがアプリの周期ログをSerial.writeする。部分書込は再試行せず累積件数を記録、次回logger集計の先頭改行で再同期を試みる。logger初期化失敗時は起動時に直接警告し、以後診断TXなし。RXコマンドは従来IMU側。ドライバやOS内部ログの出力は対象外。producerの整形・キューコピー・短い内部排他は残る。CPU/時間保証はない。
C++11 g++ -O2 -Wall -Wextra -Werror で5つのassert（通常整形、改行なし、空、767B境界、768B切詰め拒否）PASS。PC sizeof(LogRecord)=770B。ローカルgit hash-object: header 858f187c863aa22c0ae27cd90ab6108b26d3d4f2 / test 5a2899ca382cdfe39e7dd3ec9ca603b173b27494。mainのblob SHA一致。FreeRTOS実キュー・実機USBは未検証。
コード対象 f411379ca860d86c78aa260eacbabf52b5fdd55f、CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50768574758 （確認時queued、8ジョブ）。

## 定量考察（理論・仮定）
100ms待ち=100Hzの10周期相当、実際の欠落数ではない。通常周期ログはIMU3行+camera4行/秒。空キューから送信側が停止し7行の同時バースト2回を受けると、消費なしで14件中8件保持・6件破棄（手計算、起動時や実スケジュールとは異なる）。無制限の蓄積/生産者のTX待ちは避けるが、ログ欠損を前提とし計測有効性を判断する。
PCレコード770Bを仮定したqueue payload 6160B + stack予約4096B = 10256B=約10.02KiB、追加内蔵RAM初期64KiBの15.65%。StaticQueue_t、TCB、atomic、libc/driver、producer stackの増分は別。画像バッファ数は不変。7件/秒でqueue往復コピー10780B/s、10cycle/B仮定なら2core全体0.0225%（整形、zero-init、scheduler、USB、IRQ除外）。姿勢精度そのものの改善は未測定。
 
## CPU余力と次回
現SDKではruntime stats無効のため、壁時計処理時間の合算やidle hook呼出回数を絶対CPU使用率としない。次の比較案: 同一クロックで各coreに低優先度の固定整数カーネルを置き、単独時とIMU/camera/log併用時の処理件数と期限達成率を比較。これは余力プローブでありidle時間ではない。絶対idle差分が必要ならSDK再ビルドを別環境に限定し、コア別idle counter/実測区間・wrap・ISR計上を検証する。
新CI確認後、優先してPhase2の疎な整数SAD追跡基準（固定特徴点、探索幅、境界/曖昧性棄却、IMU中心予測）へ進む。ログの実機評価はdirect/queued比較でUSBホスト停止を含め、pub_skipped/gap、queue_drop、format_drop、short_write、stack HWM、内蔵最小空き、FPSを測る。loggerの余力・レコード遅延・計測欠落、driverログ干渉、実機CPUと推定精度は未検証。単独/combined baselineは維持。
