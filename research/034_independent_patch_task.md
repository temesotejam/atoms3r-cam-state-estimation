# 034: 独立patch consumer比較ファーム
2026-12-22 JST。開始main 772c87785be41aed08efae8a0cf929da31b5eedd。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、033、既存main/camera_diagnostic/pool/history/consumer/CIを確認。

## 問い
既存の4枚共有poolを増やさずに、姿勢推定用追跡をカメラ取得callbackから切り離し、処理時間と他処理への影響を計測できるか。

## 原典と確認
- 033のCI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50912374796 の全10ジョブcompleted/success（host含む）。033の統合C++回帰はCIで成功。これは実機動作の証拠ではない。
- 固定開始SHA https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/772c87785be41aed08efae8a0cf929da31b5eedd
- Espressif ESP-IDF v4.4.5 SMP https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html : core affinity、stack指定はbytes、優先度と時分割、共通メモリ競合。外部コード移植なし。
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM : 公称240MHz dual-core、8MB PSRAM、GC0308最大30fps。今回実測なし。

## 実装
新規env imu-camera-y8-patch-task はpose-history/queued-logを継承。既存の環境を残す。ESP同期済みhistoryへの参照のみ公開し、writer状態はIMU owner専有。pool.bind成功後、core0/priority1/8192B stackでpatch taskを一度だけ生成。失敗してもカメラとIMUは継続しpatch_created=0を出力。client0専有、producer側client1は軽量probeのみ。共有poolの画像コピーや容量は変更なし。taskのbankは静的領域、pollは既存033部品を1回呼ぶ。約100ms start間隔（tick丸め/遅延あり、overrun時catch-upなし）。画像ポインタを保持せず、history lock中はtask-local scalar更新のみ、ログはpoll/lease解放後。固定点16点、仮のfx=fy=145、外部回転identity、calibrated=0。観測件数を診断に使うだけで姿勢補正・観測mailbox公開はしない。実機でasync historyを有効にするには従来通り静止状態でcコマンドを送る。

## 資源と限界
既存4x19200=76800B PSRAM、追加画像0B。bank+gate 2640B（過去PC sizeof和）、追加stack予約8192B+TCB/allocator別。既知部分10832Bは64KiB暫定予算の16.53%。追加内蔵RAMの実測ではない。SAD上限71936比較/回、10cycle/比較・240MHz仮定で2.997ms、10Hzなら片core2.997%、全体1.499%。特徴選択・OS・画像読み出しは別。poll_wall_sum/max/gapは経過時間でCPU時間ではなく、成功観測の候補数は棄却分を含まない。core0で取得taskと同優先度、CPU/PSRAM競合・時分割は残るため他処理の期限を保証しない。カメラ実効FPSが低い場合や処理遅延でペア間隔140ms/結果50msを超えると棄却される。時刻校正未実施。bankの固定点は低テクスチャで失敗しうる。

## 検証
新envをCI行列に追加。今回の新コードのビルド/実機結果は未確認。再現: pio run -e imu-camera-y8-patch-task。実機比較は既存imu-camera-y8-pose-historyを対照として、同じ照明・静止/既知回転・ログ設定でcamera valid/published/failed/reads（新env readsはclient1のみ、対照は2 clientsなので直接比較せず正規化）、IMU pub_fresh/gap、patch status/stack/poll wall、memory internal_min、追加タスク期限を比較。最低1秒窓を集め、p95/p99は別途集計。実画像の精度・CPU余力は未検証。

次回: 034 CI確認と修正、特徴選択、相対回転推定、CPU余力probe。既存方針と基準envは維持。
