# 049: 常時ロバストMAP比較ファームと計測境界
2026-12-23 JST。開始main 55b9204943388907fc3a0bf1e40d7a51a82ebfde。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、046/048、robust/全点MAP、adapter、camera診断、logger、PlatformIO、CIを確認。048 CI run 51093407948 の13/13 job successを確認（ホスト回帰とESP32ビルド、実機ではない）。

## 問い・変更
同じ共有画像追跡経路で全点MAPと常時robust MAPを切替比較できるか。独立env imu-camera-y8-robust-map を追加。既存envを残す。pollGridが戻り画像リースと履歴ロックを解放した後に同一patchMapInputをrobustへ渡す。推定後の既存epoch/50ms ageゲート、map_diag と map_sample を維持。50msは暫定、時刻取得から履歴ロック取得までの待ちを含まない。姿勢フィードバックなし。条件付きcascadeは採用保留。
robust_diagに1秒の呼出数、fitAttempts合計/最大、最後の試行の時刻/epoch/入力点数/選択mask/fitAttempts/solver statusを追加。calls=0ならlast値は無効。maskは圧縮済み入力順でgrid cell番号ではない。solver status candidateは期限/epoch通過を保証しない。last attemptと最後の採用map_sampleは別サンプル。棄却後のfitも集計するが、そもそもconsumerが候補を出さない場合は計算しない。fitAttemptsは分解実行回数ではなく試行回数。既存SAD計数は採用観測のみで全計算量ではない。

## 資源（理論・仮定）
048と同じ既存予算: 全点30,000cycles/robust150,000cycles、SAD719,360、特徴選択97,920。240MHzの片コアで0.125/0.625ms、10Hzの2コア合計の推定部分0.0625/0.3125%、全3処理1.765/2.015%。30Hzなら全3処理5.296/6.046%。実CPU時間ではない。robust正規方程式最大4,320 MAC（5回×864）、残差評価等は別。入力304B・出力88Bは045ホスト測定、robust選択用入力304Bと結果mask/fitなど、実スタック未計測。追加画像0B。追加診断のスカラは32bit変数7個+64bit2個=44Bの論理容量、実ABI/stackとは別。既存8,192B patch task stackの余裕をstack_hwmで確認する。ログは1秒に1行追加、既存768B record・8件queueを維持し、queue drop/format drop/short writeも確認する。esp_timer_get_timeによるwall timeは割込み・他タスクのプリエンプションを含む。CPU余力を直接表さない。

## 検証計画・制約
今回の変更は比較envと計測経路に限定、推定器アルゴリズムと方針は変更しない。新規ビルド/実機未実施。CI matrixに新env追加。実機では同一校正・シーン・照明・画像周期、各envを反復、採用/期限/fit/stack/ログdrop/IMU周期/画像鮮度と外部真値を比較する。別々のrunなので同じ画像入力の厳密比較ではない。048の同一合成入力比較を維持する。動的場面の非識別性、事前二重利用、選択後共分散の未校正は未解決。カメラとIMUの校正、全SAD計数、CPU余力probeは次回。

## 一次資料
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、2026-12-23確認）
- Espressif ESP-IDF v4.4 ESP32-S3 timer https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html および https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-guides/performance/speed.html （wall/cycle/RTOS測定の区別、2026-12-23確認）
- 基準ソース 55b9204943388907fc3a0bf1e40d7a51a82ebfde、047/048のHuber原典・C++試験参照。
