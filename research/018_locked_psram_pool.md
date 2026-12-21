# 018: ロック付きPSRAM共有プール診断
2026-12-21 JST。開始時main 18b043e8332aede9f38f242f9af8b952f2466757。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、017、共有プール、カメラ診断、CI、環境を確認。基本方針・IMU基準は変更しない。

## 017 CI
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50741977043
host、firmware、camera-y8、camera-yuv、camera-y8-port0の5ジョブすべてsuccess。明示借用経路のコンパイル成功であり、I2C0実動作やGC0308取得成功ではない。

## 問いと設計
画像コピー/処理を共通スピンロックの外に移しても、メタデータの所有権で上書きを防げるか。016のCameraPoolにLockedCameraPoolを重ねる。予約・公開・取得・解放のみ同一ロックで保護し、コピーと読み取りコールバックは外。公開前にコピー完了、読み取り終了後に解放。ホストはstd::mutex、ターゲットはportMUX_TYPE。利用者ごと1リース、単一生産者。bindは開始前のみ、領域は全タスク終了まで生存、コールバックから画像ポインタを持ち出さない、ISR禁止、タスク強制削除禁止。C++のRAIIで読み取り解放。これはライブラリ利用者の契約で、ポインタ持ち出しを型で完全に禁止するものではない。ストップ/再初期化は未実装。
- ESP-IDF v4.4.7 SMP: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/freertos-smp.html#critical-sections — 同一スピンロックによるコア間排他、短いクリティカルセクション。コピー、ログ、待機、コールバックをその外に置く。
- ESP-IDF v4.4.7 allocator: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/mem_alloc.html — MALLOC_CAP_SPIRAMと8BIT指定、失敗確認。共有画像領域はCPUコピー用でDMAバッファとは区別。
- 固定調査対象camera 823cf9d4056e47a926a095d9f7a3a250a9ee99cd: https://github.com/espressif/esp32-camera/blob/823cf9d4056e47a926a095d9f7a3a250a9ee99cd/driver/include/esp_camera.h 。ドライバの借用画像はコピー後返却。Arduino同梱カメラの完全一致コミットは未同定（017参照）。

## 実装・試験計画
include/locked_camera_pool.hppにロック抽象と固定領域bind、長さ検証、publishCopy/read。tests/locked_camera_pool_host.cppにC++11/pthread回帰: 二利用者が異なる画像を保持中に300枚公開、前後の全画素整合、同一client再取得拒否、2000枚並行公開/読み取りで画素と時刻を照合。CIへ追加。今回記録時は新規試験の実行・ビルド結果未確認。
camera-y8-shared環境は既存camera-y8-port0から継承し、PSRAM 4枚、2利用者の順次読み取りプローブ（各1画素）、公開失敗数と読み取り成功数・sizeofを記録。ドライバ返却後のみ利用。無効なドライバ時刻は0として公開、露光時刻と扱わない。既存環境は対照として保持。ターゲット側は並列動作ではない。

## 定量考察（理論/仮定）
160x120 Y8は19,200B/枚。共有4枚76,800B、単独コピー1枚との差57,600B、ドライバ1枚を含む論理容量96,000B=93.75KiB。管理領域は従来ホスト184Bにロック、ポインタ、長さが追加。ターゲットsizeof/静的サイズ/ヒープは未計測。
30fpsで追加コピー19,200B*30=576,000B/s、読み書き合計1.152MB/s。1B当たり10cycle仮定・240MHzでは0.8ms/枚、片コア2.4%、2コア合計1.2%。同コピーの既存単独診断との差は理論0（4枚への書き分けのみ）。コピーをロックに入れればこの0.8msが他コア待機・割込遅延の候補となる。ロック6回/枚（予約・公開＋2取得・2解放）、各5us仮定では30us/枚・0.9ms/s、全体0.045%。実際の待ち、PSRAMバス競合、最大クリティカル区間、キャッシュ、シリアル、カメラDMA、タスクスタックは除外。精度は推定器未変更のため向上を主張しない。画素チェックはホストでの整合性試験で画像追跡精度ではない。
実機では単独port0との60秒比較: FPS、publish失敗、read数（原則2*publish）、コピー最大時間、driver hold、画像鮮度、内蔵/PSRAMヒープ。次はM5.begin先行＋外部I2C禁止＋明示借用ポート0、独立カメラタスクと100Hz姿勢出力、コア別負荷・最大gap・欠落を評価。実機未接続、ESP並列試験未実施。比較条件としてY8・4枚・2利用者を選択、最終仕様ではない。
