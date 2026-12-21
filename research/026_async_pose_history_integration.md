# 026: AsyncTiltと連続姿勢履歴の接続・ESP32用診断
2026-12-22 JST。開始main 493ed1f30449c7b0976be80859cb1dbcc9836ece。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、025、AsyncTilt、Tilt、main、カメラ診断、CI、PlatformIOを確認。前回CI run 50820019006 は8/8ジョブ成功（ホストとターゲットビルド、実機ではない）。

## 問い・原典
加速度補正が棄却された場合も姿勢の状態時刻は進み得る。受理カウンタや100Hz出力時刻から履歴を構成すると、これを見落とす。AsyncTilt::accel は advance の後に Tilt::accel を呼び、初回・ノルム・間隔によって補正だけを棄却する。実gyro時刻は g_、状態時刻は t_ と独立。原典は開始mainの include/async_imu.hpp blob e3d89f35904b8e5e278964da0fbb264ccd5340fd と include/tilt.hpp blob 94f05cf1b9e693500867fb9caddfbe74885fafbd。
ESP-IDF v4.4.5 ESP32-S3 SMP の task context spinlock と短い排他区間の制約 https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html 、共通時計・低ジッタ時刻と空間/時間校正 https://github.com/ethz-asl/kalibr/wiki/Camera-IMU-calibration を再確認。ホスト観測時刻を物理サンプル時刻・露光時刻と呼ばない。

## 実装
- AsyncPoseState (stateUs, gyroUs, q) と AsyncTilt::snapshot(now,out) を追加。owner task 内の値コピー。fresh(now) が偽なら出力しない。既存フィルタの計算と20ms鮮度判定は変更なし。
- PoseHistoryWriter は同一pollのgyro/accel処理完了後に1回呼び、時刻不変の無変化pollを捨てる。補正棄却でも状態時刻が進めば保存。既公開の同一状態時刻に別イベントで姿勢又は実gyro時刻が変化した場合は上書きせずepochを無効化し、次の実gyroから再開する保守的設計。すべてのリセット/モード切替で invalidate。時計自体の再設定は別契約。
- 新規 env imu-camera-y8-pose-history のみ ESP32 portMUX_TYPE に接続。既存ログキューとカメラ設定を継承。診断で epoch、stored、rejected、invalidated、writer_bytes を出力。invalidatedはsampleの戻り値の件数であり全epoch切替回数やモード切替による無効化回数ではない。カメラ側からの問い合わせ・補正適用はまだ接続しない。元の比較envは維持。
- 既存ポリシー、姿勢フィルタ、出力周期、履歴の10ms閾値は変更しない。20ms鮮度内でも15ms実gyro欠測は画像用epochを分離する。

## ホスト実行結果
ローカルgit接続はDNS失敗。GitHubコネクタから読んだ既存3ヘッダをローカルに再現し、変更前の全blob SHA (上記2件と continuous_pose_history.hpp d6a0e36bcc52b461c3d8a2c0b765164a1f04daea) の一致を確認。g++ C++11 -O2 -Wall -Wextra -Werror -pthread、およびASan/UBSanで tests/pose_history_writer_host.cpp PASS。
- 200Hz gyro/100Hz accel/1ms poll の10位相各1秒、計10000pollで2800保存・7200無変化。gyro/accel同位相2条件は200件/秒、その他8条件は300件/秒。これは合成時刻で実機周期ではない。
- 実gyro 0ms・棄却accel 3msで stateUs=3000,gyroUs=0、未確定の画像ペアは拒否し、次の実gyro 5msで受理。同時刻に遅れて追加補正が来た場合は旧epochを拒否。15ms欠測、20ms超のwall鮮度、明示リセットも検証。
- sizeof AsyncPoseState=32B、Writer=3224B、History=3184B (ホストstd::mutex込み)。新規3ファイルのローカルblob: async_imu.hpp fcfe9b533db9d7fbc9d77a13a8fe2d115720353d、pose_history_writer.hpp 22b7b4b22c90106328dd100c9c5dc195375b7705、pose_history_writer_host.cpp 2c70e5e196711918df7625c5d1f9986629415491。ESP32 ABI・ファームウェア実行は未確認。CI追加済み。

## 資源試算
Writerは履歴に状態コピー1件+管理情報を追加する（ホスト差40B）。128件の24Bサンプル=3072B。200Hz等間隔で635ms保持、300Hz等間隔換算で423ms。実際の非等間隔時の保証ではない。1ms poll、snapshot/比較0.5us、保存2usと仮定、300保存/秒なら(500+600)/2e6=0.055% (2コア全体)。実際のFPU、ロック競合、ログ、スケジューラ、追加診断のCPU時間は未測定。画像全体のコピーは追加なし。精度の改善は未測定。

## 次の課題
新規CI確認。カメラ時刻とepochの取得APIを接続するが露光時刻の校正前は診断のみ。観測鮮度・結果順序・画像期限ゲート、参照パッチ保持と有界fallback、CPU余力プローブを進める。実機の姿勢・画像・同時動作未検証。
