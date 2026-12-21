# 027: カメラ時刻と確定姿勢履歴の接続（診断のみ）
2026-12-22 JST。開始main b6d0f9250b627d5ad279c35b10b380f8d06daf3e。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、026、002、main、camera_diagnostic、履歴/プール/射影ヘッダ、PlatformIO、CIを確認。026 CI run 50831671478 全9ジョブ成功（ホストとビルド、実機ではない）。

## 問い・原典
画像共有の受信時刻ではなく、driver timestampで履歴を引けるか。Espressifの現行公開ソース https://github.com/espressif/esp32-camera/blob/master/driver/cam_hal.c の cam_start_frame はDMA開始と手動VSYNCの後にesp_timer_get_timeを保存する。https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h は起動以来の最初のDMAバッファの時刻と定義。002で監査した固定版 823cf9d4056e47a926a095d9f7a3a250a9ee99cd も同様。Arduino 2.0.16に同梱されたバイナリの正確な実装コミットは未同定。露光中心やIMUの物理サンプル時刻ではない。時間・外部校正の原典 https://github.com/ethz-asl/kalibr/wiki/Camera-IMU-calibration 。今回の接続は時刻候補の診断で、校正・画像追跡・融合を実施しない。

## 実装と制約
- 新規比較env imu-camera-y8-pair-diagnostic のみ有効。共有プールのclient0からメタデータを読む。プールのロックは取得後に解放されるため履歴ロックと入れ子にしない。既存ピクセルコピーは増やさない。追加待機・再試行なし。
- CameraPairGateは公開ticketのsequenceが増加することだけを要求。読み取りticketも同じ通し番号を消費するので連番性をフレーム欠落判定に使わない。driver_us=0、逆順、未来時刻を拒否。受信・処理時刻は鮮度診断のみ。epoch=0、epoch変更、期限超過では旧参照を使わない。候補は常に次の参照にするため失敗を引きずらないが、追跡用の参照選択ではない。
- 暫定100ms期限（現フレームの年齢、前フレームからの差と年齢）。30fps診断用の保守的設定であり、10Hzでは転送遅延が正なら前フレーム年齢が100msを超えて候補を失う。10Hz対応時はペア間隔と処理期限を別設定にする必要がある。方針の10Hz目標を変えない。
- main側からepochを取得し、pairで同一epochの確定gyro区間を確認、ロック外で2姿勢を補間、withCurrentでepochを再確認する。結果はカメラタスクの診断カウンタのみ。readyは時刻問い合わせ成功であり姿勢精度/観測信頼度ではない。epochは受信側で読んだ値なので露光時のepochとは限らない。履歴のbracketに入らない場合は拒否される。未確定tail、履歴外、欠測、リセットなどをunavailableにまとめる。今後詳細理由を区別する。withCurrent以降のリセットもあり得るので、実際の補正適用は別の原子的ゲートが必要。
- 基本方針、フィルタ、既存envは不変。新規CIを追加。ESP32側は未ビルド/未実行。

## ホスト検証
独立C++11ゲートをg++ -O2 -Wall -Wextra -WerrorおよびASan/UBSanで実行しPASS。10,000合成フレーム(33,333us間隔、20ms受信遅延)、1 seedと9,999 candidate。重複、逆順、未来、ゼロ、epoch変更、epochなし、期限境界、期限超過を検証。sizeof gate=32B、Pair=24B (ホスト)。試験blob: header 8e0038d2c11eb31700d8d738a612d51f5729e3d8, test 85fcebcca798252b4ab5e09c02614c66477ff534。既存履歴の連携・ESP32ロックは今回ホスト実行対象外。

## 定量試算
30fpsでは最大毎秒30回のepoch照会、pair照会、epoch再確認（3短排他、1組につき最大14二分探索反復と2回の補間）。3ロック合計10us、補間・ゲート等10usと仮定すると20us/フレーム、600us/秒、2コア全体0.03%。実測ではない。追加画像RAM/コピーは0。ホストゲート32B、8理由+2結果のuint32カウンタ40B、最大時間8Bの論理永続増分80B（配置/ABI除外）。一時Pair24B、履歴Pairは既存設計120B、Quat2件32B等。スタック最大値は未測定。
30fps・20ms受信遅延なら前フレーム年齢53.3ms、100ms予算内。10Hzでは120msで拒否。焦点距離145px、180deg/s、片側5ms時刻誤差なら画像中心2.28pxの理論誤差（022と整合）。校正なしに狭域SADへつなぐと誤追跡し得るため、まず診断で時刻の可用性を測る。

## 次
新規CI確認、参照パッチ保持・有界再探索（画像処理の基準を優先）、10Hz/30Hz別の期限と失敗理由、実機時刻校正、CPU余力プローブ。実機・精度改善・CPU実測未実施。
