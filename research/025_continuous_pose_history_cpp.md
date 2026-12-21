# 025: 連続姿勢履歴のC++実装・確定済みジャイロ区間と公開ゲート
2026-12-21 JST。開始時main 0cc7c890a313206b49e1ac1a46dc02abaa07a6aa。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、024、rotation_prediction.hpp、async_imu.hpp、tilt.hpp、locked_camera_pool.hpp、024のJSモデル、CIを確認。基本方針・既存ファームウェア・目標値は変更しない。

## 問いと原典
前回のepoch管理に加え、画像時刻が実ジャイロの最新時刻より新しい場合、後から欠測が判明する前に画像補正を公開してしまわないか。ESP-IDF v4.4.5 ESP32-S3 SMPのspinlockと短い排他区間の指針 https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html 、Kalibrの低ジッタ・同一時計による空間/時間校正 https://github.com/ethz-asl/kalibr/wiki/Camera-IMU-calibration (2023-05-24更新) を参照。外部コードのコピーなし。実機SDKのABIや実測の根拠ではない。

## 新規実装
include/continuous_pose_history.hpp (blob d6a0e36bcc52b461c3d8a2c0b765164a1f04daea) は既存RotationHistoryを残した別のC++11固定容量部品。
- 状態時刻と最後の実gyro時刻の単調性・間隔・鮮度を独立に判定。既存20ms基準は変更せず、比較条件10ms。非有限/異常ノルムQuatや隣接姿勢の最短回転30度超で連続区間を切る。Quat符号反転は同じ姿勢として扱う。時計リセットと通常のinvalidateを分離。
- 0,5,10msの状態があり、実gyroは0msのみの時点では、将来15msに欠測が判明することを予知できない。そこで pair は画像の後端 t1 <= last real gyro を要求する。正常な次の実gyroが到着してギャップ条件を満たせば問い合わせ可能。未確定の末尾を使用しない保守的な方式で、センサ誤差の保証ではない。
- 同一ロックで両端の最大4サンプルを値コピーし、補間・画像探索をロック外で実施。withCurrent はepoch一致判定と短い結果公開操作を同一ロック内で実行できる。コールバックには固定時間のコピーのみ許容、OS呼出し・別ロック・ログ・画像計算を禁止。キューを後から消費する場合は消費側でもepochを再確認する。epochだけで観測鮮度や同一epoch内の結果順序は保証しない。
- 不正時刻のpushは拒否し既存履歴を変えない。実際の時計異常や推定器faultは呼出側が明示invalidate/resetClockする契約。単一writer、同一状態時刻の複数センサイベントを処理し終えて1回登録。ESP側ロックアダプタは未実装。

## ホスト検証（実行済み）
tests/continuous_pose_history_host.cpp (blob 77435ba71f1bd09f9e6af16e79cf6072d6b62220)。ローカル環境はgit DNS解決不可のため、接続先で読んだQuat定義と標準ヘッダを再現した最小tilt.hppを使用。新規2ファイルのgit hash-objectはGitHub再取得blobと一致。既存ヘッダ込みの完全統合はCIで検証する。
- g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread でPASS。固定seed 0x12345678、512挿入/10240ペア問い合わせを等間隔時刻からの独立算術参照と照合。15ms欠測、正常gyro到着前後のゲート、符号反転、180度ジャンプ、NaN、重複時刻、リセット後の旧epoch公開拒否を確認。
- std::mutexと2本のホストスレッドで20,000挿入（97件ごとにinvalidate）し、取得と公開を並行実行。最初のランでは成功公開0件だったため最新時刻を共有し開始時の同期を入れ、最低1件の公開をassertする試験へ修正。最終通常実行2611件、ASan/UBSan実行4844件の公開成功（スケジューリング依存で性能指標ではない）。ASan/UBSanもPASS。TSan/ESP32上の実スピンロックは未検証。
- .github/workflows/firmware-ci.yml に回帰追加。新CIの完了未確認。

## 資源・遅延（理論/仮定）
128 x (8B timestamp + 16B Quat)=3072B。ホストsizeof(履歴、std::mutex込み)=3184B、Pair=120B（4件96B+epoch/2時刻24B）。ESP ABIの実測ではない。リング保持幅は200Hz等間隔で635ms。最大14回の二分探索、4件の値コピー、書込時の正規化はロック外、短いdot判定はロック内。以前と同じ仮定（200Hz書込2us、30Hz取得5us）に30Hz公開2usを追加すると全2コア時間の(400+150+60)/2e6=0.0305%。実CPU時間、排他待ち、FPUコンテキスト、補間は別途計測。
- 200Hz実gyroが規則的なら確定待ちは0〜5ms（時計・取得・スケジューリング遅延を除く）。画像30Hzの周期33.3msの最大15%相当、平均2.5msは位相一様の仮定。100Hz姿勢出力は待たせない。画像処理側で非同期に再試行するか期限で破棄。実gyroが来なければ待ち時間の上限は保証されないため、画像保持を無期限にしないこと。
- このゲートは欠測を跨ぐ画像補正を減らす一方、補正遅延と棄却率を増やす可能性がある。実画像の追跡精度は未測定。カメラとIMUの時刻校正・露光時刻の問題も未解決。

## 次の課題
AsyncTiltのstate_t/last_real_gyro_t/有効性を取得するAPI、同一時刻イベントの集約と実機タスクの接続、ESP32のロック実装、結果の鮮度・順序ゲート、参照パッチのみ保持、有界fallback。先にCI結果を確認。実機・画像・CPU余力・推定精度は未検証。
