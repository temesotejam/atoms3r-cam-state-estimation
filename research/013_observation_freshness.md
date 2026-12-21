# 013: 観測鮮度と出力周期の独立診断
2026-12-21 JST。開始時main 30e5472c341c7c6003ad7d04ee3cac0133deb0da。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、012、main、Tilt/AsyncTilt、CI、platformio.iniを確認。推定器・方針は変更しない。

## 問い
高頻度で姿勢候補を公開しても、観測が新しいとは限らない。センサ更新マスク、フィルタ受理、候補公開を区別し、加速度補正が止まった場合を可視化する。

## 実装
- EventClock: gyro/accelの生マスク時刻と受理時刻を独立して記録。前回時刻は1秒の集計境界をまたいで保持し最大間隔を測る。未観測のageは-1。時刻はホスト読み取り中点であり物理センサ時刻ではない。加速度は補正成功のみ受理とする（初回・ノルム棄却等を除外）。mode切替/faultで受理時計を消去、生マスクは保持。mode_changes>0の報告区間はモード比較から除外。
- PublishClock: 10msの位相固定、遅延した場合最新期限の候補を1回だけ作成し古い期限をスキップ。候補は既存のqコピー、現在時刻への追加予測なし。100Hzは目標であり保証ではない。pub_freshは既存gyro鮮度判定を通った候補数（絶対方位・重力観測の有効性・精度保証ではない）。外部共有APIや並行consumerはまだない。1秒ログのq_candidate/freshは直近の公開候補（mode切替時はfresh無効化）。pub_ageは候補生成の経過時間、used_g/a_ageはログ時点の受理時刻からの経過で、同じ値ではない。
- timing行はraw/used age、各最大イベント間隔、pub件数・fresh件数・skipped・最大gap・最新期限からの最大late、mode_changes、前回ログ処理全体の壁時計時間を出す。最大間隔は次イベントが到着してから更新されるため進行中の欠測はageを見る。skipは公開期限の欠落でありセンサ内部欠測数ではない。lateは最新期限からの遅れなのでskipと併読する。ログ時間はフォーマット/heap問い合わせ/USB等を含むwall timeで、CPU activeではない。

## 定量比較（理論/試験設計）
200Hz gyro、100Hz accelを仮定。生加速度が継続し補正が100ms停止するとraw_a_ageは概ね0..10ms、used_a_ageは100msに達し得る。gyro freshのみでは区別できない。10ms周期で実行時刻10,20,45msの場合、30ms期限を1回スキップ、実公開間隔最大25ms、最新期限40msに対し5ms遅延。100Hzの件数だけではこの欠落は判別しにくい。
追加RAMのホストABI見積: EventClock 24B×4、PublishClock 48B、Quat 16B、フラグ/カウンタ/時刻等約24B、合計約184B（アラインメント・ターゲットリンク差を含まない）。最大600 raw+600 accepted+100 pubイベント/秒を想定（400/200Hz、全受理仮定）。1イベント2us CPU active仮定なら2.6ms/s、2コア全体0.13%。ポーリング毎のdue判定、ログ、OSは別、実機未計測。既存ログに約300B/s追加と仮定するとUART 115200 8N1換算約26ms/sの線路時間に相当するがUSB CDCなので実際の転送時間には適用できない。prev_log_wall_usとpub_skippedを同時に観測する。
精度そのものは変更しない。非同期方式の遅延観測再伝播、センサ内部時刻、実ODR/CPU、物理静止判定は未解決。

## 検証
tests/diagnostic_clock_host.cpp: 未観測、時刻0、重複・逆順、報告境界、観測/受理鮮度分離、25ms公開間隔、スキップ・再初期化をassert。CIへ追加。作成時点ではC++実行・ESP32ビルド結果未確認。実機未接続。

## 一次資料
- M5Unified IMU API https://docs.m5stack.com/en/arduino/m5unified/imu_class （独立更新マスク）
- 固定M5Unified https://github.com/m5stack/M5Unified/tree/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6
- ESP-IDF v4.4 ESP Timer https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （起動後のマイクロ秒時計、遅延処理）

次回: CI結果を確認し、カメラ単独の取得・バッファ寿命と共有負荷の基準実装に進む。基本方針変更なし。
