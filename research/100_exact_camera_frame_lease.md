# 100: 撮影通知と同一画像のexact lease（遅延worker接続の前提）
2026-12-25 JST。開始main ef03b24824362118768cfbe57128249dbe137723。README/AGENTS/PROJECT_POLICY/TINY_NN、索引、060/093/098/099、pool/locked pool/patch consumer/owner mailbox/transaction/lifecycle/QR、カメラ診断の呼出箇所を確認。099 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51642931653 の24/24ジョブ成功をAPI確認。実機未接続。

## 問いとコード監査
固定遅延ownerの要求に対し、workerが同じ撮影IDの画素を取得できるか。既存CameraPool::acquireはlatestのみを取得し、4 slotでも未使用slot優先ではなく先頭から最初の空きslotを再利用する。readerがいない場合は2 slotを交互に使用するため4 frame履歴ではない。遅延後のread()は別画像を返し得る。取得時のIDはreader ticket.idではなくFrame.sequence（writer ticket.id）。連番とは限らない。LockedCameraPool::publishCopyも従来は発行IDを返さず、publish成功後にlatestを再読する方式は不要なraceとなり得る。さらにreserveからcancelまでの間にpayloadを上書きできるため、cancel後に古いslot metadataが残っていてもそのIDの画素とは限らない。

原典: https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h および https://github.com/espressif/esp32-camera/blob/master/driver/esp_camera.c （取得/返却によるdriverバッファ寿命、2026-12-25参照、上流SHA未固定）。今回の変更はdriverの直接leaseでなく既存の共有コピーpool。外部コード移植なし。

## 実装
- CameraPool::reserveで成功したslotの旧Frameを無効化（cancelでも復活させない）。従来のlatest保護、先頭空きslot方針、reader保護を維持。
- acquireExact(client, sequence, driverUs, Frame&) を追加。writerのslotを除外し、完全一致した公開済みslotのみ取得。失敗で出力不変。既存latest API維持。
- LockedCameraPool::publishCopyの任意Frame出力で成功した公開ID/driver/received時刻をproducerに返す。既存4引数呼出はそのまま。通知時は値コピー、失敗時は出力不変。
- readExactは既存RAII leaseでcallback実行中の画素を保護。lock内ではmetadata操作だけ。ACKはreadExactから戻り全bankアクセスも終えた後に送信する。exact missでは別画像で代替せずcaptured=false/usable=falseを同一ticketで返し、ownerが論理参照を破棄・次回seed。worker bankは旧bankを誤用せず次回seedで置換する。このACK接続自体は未実装。
- exact取得はbest effortであって通知からworker取得までのslot予約ではない。epoch/cal/期限検査、撮影通知queue、gyro bracket、worker QRとACKの本接続は次段階。カメラタスクが現在のファームでexact APIを利用しているわけではない。

既存2つのhost試験を拡張: 旧画像をlatest更新後取得、時刻/lease ID/client不一致、reserve/cancelによる失効、callback内で新画像を公開してもlease中の画素が不変、公開通知値と失敗時不変。既存CI対象なのでworkflow変更なし。ローカルGit DNS失敗。追加C++試験はこの回では未実行・CI確認待ち。

## 合成スケジュール（実行済み）
tests/exact_camera_frame_schedule.js をV8で実行。10/30Hz（周期100000/33333us）、4 slots・他leaseなし・先頭空きslot選択、次の公開2ms前にreserve、公開からworker開始まで固定lag 5/20/30ms + 0..60msの整数jitter（61点/条件）、処理8ms・壁期限50ms（ちょうど可）を仮定。6条件366件。比較はlatestを安全に照合した場合 vs exact。画像品質・通知/gyro条件・次のframeとのpending競合は含めない。
| Hz | lag ms | latest一致/61 | exact一致/61 | latestかつ期限内 | exactかつ期限内 |
|---:|---:|---:|---:|---:|---:|
|10|5|61|61|38|38|
|10|20|61|61|23|23|
|10|30|61|61|13|13|
|30|5|29|60|29|38|
|30|20|14|45|14|23|
|30|30|4|35|4|13|

30Hz、lag30msで期限内に一致画像を取得できる条件は4→13（61条件中）。latestだけでID照合しないと57/61で別画像を処理するモデル反例。exactで利用可能な窓は無lease時おおむね2周期−copy=64.666ms、latestは1周期未満。これは均等な合成条件の件数で、実機成功率や精度ではない。期限超過や他leaseによるslot選択変化もあり、4 slotを4 frame保持保証とは解釈しない。

## 資源（設計値）
追加画像バッファ・永続領域0B。任意Frame出力24B（uint64×3、既存型）、別通知キューの管理領域/値コピーは未実装。exact探索最大4 slot、固定個数のID/時刻比較、reserveごとに最大24Bのmetadata無効化。1画像300 cycleと仮定すると30Hzで9000 cycle/s、240MHz×2全体比0.001875%（lock、OS、copy、追跡、QR除外）。実測cycle/stack/精度未確認。4 slot/2 clientではreader最大2 distinct slots＋latest 1のためwriter idle時に最低1 slot空き（serial枯渇や異常除外）。今回追加のexactもreader上限を維持し構造上のwriter余地は変えないが実機帯域・競合は別評価。
## 次
新CI確認。producerのFrame通知をownerへ値コピーし、exact miss/期限/epoch/cal/参照IDを明示したworker ACK、共通D射影・QR・bank昇格を接続する。固定遅延から現在姿勢の高周期予測と長時間3D NEES/NISを継続。基本方針・既存ファーム設定変更なし。
