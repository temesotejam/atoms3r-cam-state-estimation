# 055: 共有client1の独立画像走査負荷
2026-12-23 JST。開始main 8556daa733cb24f7e9d69221275f64aa8fb2741a。README/AGENTS/PROJECT_POLICY/TINY_NN/索引/054、camera_diagnostic.cpp、locked_camera_pool.hpp、shared_camera_pool.hpp、camera_frame.hpp、log、PlatformIO/CIを確認。054 Actions run 51172910177は20/20 jobs success (https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51172910177)。今回のC++/ESP32試験はCIへ追加、コミット前は未実行。実機未接続。

## 問い
同一カメラを用いる別用途の有界画像処理を、姿勢診断と1kHz模擬制御と同時に走らせられるか。既存client1はcamera producer内で1画素を読むだけで、実質的な別画像処理負荷を評価できない。

## 実装
比較env imu-camera-y8-robust-map-image-probe は手動制御probe envを継承。client0は既存patch task、client1は新しいCore0/priority1/stack4096Bの独立task（暫定選択、約10Hz）。producerのclient1 readをこのenvだけ無効化。従来env維持。各pollは最新の1枚をlease、受信時刻から100ms以上経過・未来時刻・0は棄却、処理済み以下のticket idを重複扱い。sequenceはreadにも消費されるticket idで、差から欠落枚数を推測しない。時刻はreceived_usであり露光時刻ではない。Y8 160x120の輝度和と水平隣接差絶対値和を走査。callback外にpointerを残さず、callback内の待機/ログなし。lease解放後の時刻で期限判定。新しい画像バッファ/ドライバfbなし。1秒窓でpoll/empty/duplicate/stale/bad/scan/on_time、read/scan wall、受信age、gap、stackを記録。read wallはacquire/release含む、scan wallはcallback内判定含む、双方ともpreemptionを含みCPU時間ではない。late scanも計上。read失敗/重複/stale/bad/scanでpollを分解。on_timeはscanの部分集合であり、10Hzの予定slot達成率ではない。shared readsはproducerによるread数なので新envでは0が正常。4 slots/2 clients/単一writerの契約上、最大2つの異なる旧leaseとlatestを除いても1 slotがwriter用に残る（serial枯渇等は別）。readerによる書き込みや強制task削除は不可。

## 原典と資源試算
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz dual core、8MB PSRAM、GC0308最大30fps（実効値ではない）。
- ESP-IDF v4.4 https://docs.espressif.com/projects/esp-idf/en/release-v4.4/esp32s3/api-guides/external-ram.html : external RAMとFlashのcache共有、大きなアクセスでcache不足/コード実行への影響。固定SDKの実効帯域は未測定。
- ESP-IDF v4.4 https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html : pinned task・stack bytes。
- pool/driver条件の根拠は開始main上の上記ソース。外部コードの移植なし。

1走査19,200 logical bytes、19,080水平差、輝度和最大4,896,000、水平差和最大4,865,400、uint32内。10Hzで192,000 B/s (187.5 KiB/s) logical read、190,800差/s、30Hzなら576,000 B/s（比較試算のみ）。cache line/PSRAM bus bytesではない。1画素8/20/40 cyclesを仮定すると1走査0.64/1.60/3.20ms、10Hzで全2core 0.32/0.80/1.60% (Core0は倍)。OS/cache/ログ/待機は含まない。追加frame RAM 0B、pool 76,800B維持、1 driver fb維持、追加stack予約4096B+TCB等（実機static/heap未測定）、結果構造論理8B。4slotの総アクセス範囲は32KiBを超えるため1フレームが19.2kBでもcache競合なしとは言えない。

## 試験と次
tests/image_probe_host.cpp にゼロ/最大/水平交互/垂直交互画像、異常長・期限・重複・未来時刻、2つの異なるleaseを保持した100回publish後の不変性試験を追加。CI実行結果待ち。C++ソースのホスト実行は今回未確認。画像scanは別処理の合成proxyであり、認識精度や実用NN負荷の保証ではない。
比較: manual baseline と image-probe envを同一環境で c→正常ログ→p、10秒の共通窓でIMU周期、camera FPS、patch/map採否、全SAD、制御期限達成率、image scan/on_time/read wall、heap/stack、logger dropを比較。追加task作成失敗、画像異常、ログ欠落は試験無効。ログ境界の部分窓は054上下界を利用。新CI確認後、実ログの窓照合/計測負荷、IMU事前二重利用回避の融合設計に進む。基本方針と推定アルゴリズムは変更しない。
