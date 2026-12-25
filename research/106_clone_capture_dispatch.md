# 106: 撮影通知から履歴伝播・owner dispatchへの接続
2026-12-25 JST。開始main 8c24b9c6e0a42459013185b0ef38ab1fd6781329。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、105/093、実履歴・atomic・owner transaction/mailbox・exact worker・projection・pool・CIを確認。105 push CI 全24/24 success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51692832728 。

## 問いと原典
撮影通知の生ID/時刻を受け、許可された論理時刻までgyro履歴を伝播して、同じ時刻の姿勢からD/Cを生成し、安全にdispatchできるか。Espressif camera API https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h はtimestampを最初のDMA bufferの起動後時刻として記述。露光中点ではない。共通時計 https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html はus時計を記述。M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM は最大30fps・240MHz dual core。2026-12-25閲覧、上流SHA未固定、外部コードコピーなし。実機の時計対応・露光時刻は未検証。

## C++接続と契約
CloneCaptureNoticeはproducerの公開ID/driver_us/received_us、取得時点のepoch/calを値として伝える。古い通知に現epoch/calを付け直さない。現exact workerはticket.stamp==driver_usを要求するため、補正時刻を混ぜない。callerが固定遅延等の論理horizonを決める。adapterはepoch/cal/順序/受信時刻/壁期限/idle/horizonを検査し、実gyro履歴からexact時刻へ既存atomic伝播、現在と参照の姿勢から既存projection生成、壁時刻を再取得し、既存transactionに送る。前方サンプル未到着はwait、履歴欠落はfault。busy時は画像を棄却/保留する判断をcallerに残し、IMU伝播は別途継続する。伝播成功後の投影/期限/送信失敗でも確定q/P/clockを巻き戻さない。失敗prefixもclockが示す。clone増設は送信成功時のみ。送信直前の時計検査はスケジューラ停止まで原子的に保証しないためACK受理期限は維持。maxAgeはtransport設定と同じ値をcallerが渡す。実タスク接続・通知保持ポリシー・リセット時のproducerタグ整合・実時刻校正は未実装。

## 検証
新C++回帰は101位相×13条件=1313件、正常時にbusy拒否・seed ACK・pair D/C一致を101回追加。epoch/cal、通知時刻、horizon、履歴不足/gap、後段期限、送信失敗、壁時刻逆行、通過済み時刻、不正外部校正を検査。2^54超の整数us。CIに追加。ローカルgit DNS解決失敗のため新C++は未コンパイル/未実行。
独立JS timing gridをV8で実行済み。初回時点の画像年齢0〜50ms（1ms刻み）、伝播+投影時間0〜10ms（1ms刻み）、期限50ms、他の失敗なし。561条件中、初回チェックのみなら561件送信候補、再チェックでは506件、55件は期限超過として除外。これは等重みの合成条件であり実機頻度ではない。処理済みgyro状態は保持する。Node CLI/新CI未確認。

## 資源
追加永続状態・画像バッファ0B（adapter自体の設計）。通知値5×uint64=40B、30Hzで1方向1コピーなら1200B/s。既存history400B/atomic scratch408Bを再利用、追加stack/RTOS queue管理領域は未測定。既存D/C生成と伝播以外の追加時計読出し+比較を1画像合計2000cycleと仮定すると30Hz/480MHz=0.0125%（両コア合計、OS/キュー/伝播/QR除外）。最大15区間のcatch-up、実際の画像共有占有・期限・CPU・精度は要測定。目標値・既存firmware設定は変更しない。

## 次
106 CI結果確認。producer通知の固定容量queue、epoch/calの取得時点整合、ownerのhorizon・待ち通知の保持/破棄、worker通知駆動、遅延姿勢から現在への高周期予測、長時間雑音付き3D NEES/NISを進める。
