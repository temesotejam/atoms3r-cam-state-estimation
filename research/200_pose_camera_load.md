# 200 同一5秒姿勢診断での実カメラ負荷比較環境
2026-12-29 JST / parent 5847feaf7205eab92d192a04fbd6eb2169cc578f

## 問い・確認
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#199、#015、実camera診断・pool・scan・2core probe・CIを確認。#199 run 52499146807 全27 jobs success（実型phase回帰・ESP32 buildを含む、実機ではない）。https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52499146807
400Hz producer / 1kHz consumerの同じ診断で、cameraなし、QQVGA Y8取得/返却、同取得+共有pool copy+lease scanを比較できるか。既存の長時間IMU+camera環境とは異なる有限5秒の合成pose transaction診断。

## 一次資料
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM : GC0308、最大30fps、8MB PSRAM、2x240MHz。Y8は公式出力一覧にないため旧driverでの実機検証必須。
- https://docs.m5stack.com/en/homeassistant/cameras/atoms3r_cam : GPIO18 power、SCCB12/9、XCLK21 20MHz、DVP配線を既存診断と照合。
- 固定Arduino SDKヘッダ（#015監査） https://github.com/espressif/arduino-esp32/blob/54927338eb6ae00a67aba53b7f44747cf2dfd0d2/tools/sdk/esp32s3/include/esp32-camera/driver/include/esp_camera.h
- https://github.com/espressif/esp32-camera/blob/master/README.md と https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h : fb_get/returnと1buffer/PSRAM負荷。masterは2026-12-29閲覧、固定旧SDKと同一とは主張しない。

## 設計
既存pose-use-cross-coreを残し、camera/scan envを追加。初期化は計測開始前、両camera modeともSCCB0借用、QQVGA、Y8、1 driver buffer、WHEN_EMPTY、PSRAM。camera workerはcore0 priority1、4096B stack指定。既存poseと共通firstUs、100ms×50枠、過去枠を追わず最新枠だけclaim。待機はvTaskDelay(1)のためtick/OS overhead込み。getはブロッキング、枠をまたぐ取得は期限内成功に数えず、共有処理は期限内なら開始。期限後でも借りたbufferは必ずreturn、走査開始後は最後まで処理。driver timestampを露光として扱わず、poolには0を渡す（load専用、観測に使わない）。共有modeのみ既存4slot/2client poolのclient1で同期lease scan、driver return後に走査、画像pointerを保持しない。独立した別アプリtaskの競合ではなく同じcamera workerの直列copy/scan負荷。追加Serial出力は3worker完了後、driver自身のエラーログは除外できない。getが返らない場合結果出力されない、強制deleteなし、driver解放は再起動任せ。init失敗で試験中止、task生成失敗はcreated=0。countsOkだけで成功判定せずcreated、valid、onTime、pose側workersOk/countsOk/phaseOkを確認。撮像の真の時刻・精度・CPU時間は測定しない。

## ホスト検証・予算
実g++ C++11 -O2 とASan+UBSan各535077 poll時刻（100開始位相×5poll間隔）、全50枠の期限境界、重複/範囲外/skip計数を独立seen配列と比較PASS。PC slot state sizeof=8B。検証blob header ef0c6c4ac57031850e900b86559d7dd21829f7fe / test 7c824f6fcb9bb3bfd22d7979cbe884f00702e12b。ESP32 targetとcamera driverは未実行。
QQVGA Y8 19200B/枚。取得のみdriver payload 19200B（実DMA等別）、共有追加4x19200=76800B PSRAM、合計96000B。最大10 scan/s、192000 pixel/s、190800横差分/s。copy読書384000B/s+scan読192000B/s=576000B/s追加論理帯域（cache/DMA実転送別）。copy+scan 1/2/5ms/枠の仮定は片core1/2/5%、dual合計0.5/1/2.5%。get待機wallはCPU占有と区別。2 histogram 128B、slot 8B、その他報告・pool metadata・stack・driver内部RAM別、実sizeof/heap minを出力。姿勢精度の改善は主張しない。
次: CI確認、実機で同照明/scene/clock、各mode複数回boot比較。driverエラー・実効valid fps・ontime率・pose p95/p99/skip/reject・heap/stackを取得し、独立scan taskやcore配置は別比較。実機未接続、ビルド結果未確認。方針/本番変更なし。
