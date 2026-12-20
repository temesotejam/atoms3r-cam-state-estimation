# 007: 非対称周期のIMU姿勢推定基準と計測インターフェース
2026-12-21 JST / Phase 0-1準備。基準main f2c529ec32ee48bf7aab56a4c61bd1f0a2281380。
README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、003、004、006を確認。基本方針変更なし。実機未接続。

## 問い
ジャイロ400Hz、加速度200Hzの独立更新を採用しても静止時の傾斜収束を維持できるか。重複補正と並進加速度による誤姿勢をどう扱うか。

## 原典（2026-12-21確認）
- Mahony, Hamel, Pflimlin, Nonlinear Complementary Filters on the Special Orthogonal Group, IEEE TAC 53(5), 1203-1218 (2008), DOI https://doi.org/10.1109/TAC.2008.923738 ; 著者所属機関の概要 https://researchportalplus.anu.edu.au/en/publications/nonlinear-complementary-filters-on-the-special-orthogonal-group/ 。加速度とジャイロによる明示的相補フィルタを基礎とする。本稿の離散分割・比例のみの試作は論文の完全なPI実装ではない。
- M5Stack公式 https://docs.m5stack.com/en/arduino/m5atoms3r/imu は M5Unified >=0.2.17、M5GFX >=0.2.22、ボードマネージャ >=3.2.2 を例示。https://docs.m5stack.com/en/arduino/m5unified/imu_class は update のセンサマスクと getImuData を記載。https://github.com/m5stack/M5Unified/blob/master/examples/Basic/Imu/Imu.ino の公開例も更新検出後に取得する。これらは現行公開資料であり、004のArduino 2.0.16候補との互換性を証明しない。採用版固定・ビルドは次回。003の固定コミット監査も参照。

## ホスト参照モデル（設計仮説）
q=(w,x,y,z), body→world, 右手系、ジャイロrad/s、加速度はg単位の比力（静止時 world +Z）。デバイス軸とbodyの対応は実機校正で決定。ジャイロごとに q←normalize(q+0.5 q⊗[0,(gyro-bias)dt_g])。加速度新規観測ごとに予測上向き h=R(q)^T z、e=normalize(a)×h、q←normalize(q+0.5 q⊗[0,kp e dt_a])。kp=2/s、加速度ノルム0.9〜1.1gの暫定ゲート、最大時刻間隔20ms。積分器は一次近似で角度が大きい場合は指数写像との比較が必要。分割は小ステップでの近似、遅延補正未実装。同時刻のジャイロ処理後のみ加速度を受理。最初のサンプルは時刻アンカー。加速度の棄却でも時刻を進め、後から過去の補正をまとめて適用しない。古い/重複時刻を拒否、ジャイロ欠測が20msを超えたら無効をラッチ。再初期化は呼出し側。初期姿勢は既知の単位qを仮定し、実機では静止時重力から初期化しyawは任意原点。固定既知バイアスのみ、オンラインPI、磁気、視覚、位置は未実装。
独立周期で補正のdtを加速度の実時間間隔にする。400Hzのdtを200Hzの補正に流用すると小角近似では有効ゲインが半分になる。更新フラグがない観測を新規扱いしない。

## ホスト思考実験
[tests/imu_multirate_reference.js](../tests/imu_multirate_reference.js) を作成。JSエンジンで同等の関数とassertを直接実行（保存したNode CLIファイルの実行そのものではない）。無雑音・理想的に整列した時刻グリッド、初期20度roll、一定比力、既知の単位q。結果:
| 条件 | 結果 |
|---|---:|
| 400/400Hz、2s後roll | 0.36641 deg（補正800回） |
| 400/200Hz、2s後roll | 0.36276 deg（補正400回） |
| yaw 90deg/s×1s | 89.999884 deg |
| 静止・Zジャイロbias 1deg/s×10s | 10.000000 deg |
| 同条件・既知bias減算 | 0.000000 deg |
| a=[0.3,0,sqrt(0.91)]g、5s | pitch -17.45684 deg（真値0） |
| a=[0.4,0,1.2]g | 補正0回 |
重複・旧時刻・長いギャップ、単位ノルムのassertも通過。並進の反例は比力ノルムが厳密に1gにもかかわらず約17.46度の偽傾斜が発生。ノルムだけでは観測信頼度を保証できない。静止重力と並進加速度の区別には運動仮定、視覚、追加情報が必要。innovationや時間整合性のゲートも万能ではない。この反例をNN/従来手法の共通回帰試験にする。6軸IMUの絶対yawは観測不能。

## 演算とメモリの予算（理論、ESP32実測なし）
400/400→400/200で補正処理回数50%減、ジャイロ積分回数は不変。各イベントの経過時間をTg,Ta usとし、CPU active timeである場合のみ、2コア全体の負荷[%]=(400*Tg+200*Ta)/20000。例: Tg=20us, Ta=20usなら0.6%、双方400Hzなら0.8%。I2C、OS、カメラ、ログを含まない仮定。単コア最悪処理時間と期限も測る。各イベントは固定長ベクトル、四元数積、正規化、加速度時のみクロス積とノルム。平方根/除算コストは実測する。初期C++設計の永続状態: q float4=16B、bias float3=12B、kp float=4B、gyro/acc時刻 uint64×2=16B、flags/countersは別（基本48B、padding/stack/履歴/計測除外）。NN不要。姿勢出力100〜200Hzは独立した読出しで、観測鮮度と有効性を添える。

## 計測ファームウェアの最小構成案
単一IMU所有者が update mask と観測時刻を管理→純粋C++フィルタへ gyro(t,rad/s), accel(t,g)→固定サイズの原子的snapshot。初期は200Hz基準、400/200はレジスタreadbackと新規観測率確認後に比較。遅延した加速度はこの参照モデルの対象外。FIFO/センサ時刻の復元前はホスト読出し前後を記録し、センサ時刻と主張しない。gyro biasは静止を別途確認した校正区間で平均、温度・再現性を記録。加速度の単位・軸・符号を六面静置と既知回転で確認。異常時の有効性と欠測回数を公開し、絶対yaw/位置は無効。1kHz模擬アプリの期限を004の手法で同時記録し、フィルタ単独とIMU込みを分離測定。ヒストグラムと最大値はホットパス固定領域、シリアル出力は低周期に制限。M5Unified版と依存関係の互換性確認後にPlatformIO/CIを実装する。
次回: C++参照移植とホスト回帰試験、M5Unified/M5GFXの対応版固定・PlatformIO最小ビルドを試す。Mahony完全PI/Madgwickとの公平な比較は後続。実機精度、CPU/RAM、同期、実機ビルドは未検証。
