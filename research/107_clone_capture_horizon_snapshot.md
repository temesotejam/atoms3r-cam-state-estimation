# 107: 撮影通知の保留と固定horizonのスナップショット順序
2026-12-25 JST。開始main f4e44531d702657cb2c529a2fdcb38894fdcf931。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、093/096/106、dispatch/locked poolを確認。106 CI 全24/24 success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51700785334 。

## 問い
通知キューの読み出し後に壁時計を更新し、その新しい時刻から融合horizonを進めてもよいか。またhorizon待ちの通知を最新通知で置換してよいか。原典: ESP-IDF v4.4 ESP32-S3 FreeRTOS https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html (xQueueOverwriteは長さ1の値コピー、task context; 通知は起床に用い、40Bの値はqueueに置く)。M5Stack https://docs.m5stack.com/ja/core/AtomS3R-CAM (最大30fps、240MHz dual core)。2026-12-25閲覧、上流SHA未固定、外部コードコピーなし。

## 合成検証
tests/clone_capture_horizon_snapshot.js をV8上で実行。整数ms、壁スナップショット100、固定遅延20、撮影70〜110、公開遅延0〜20、処理中の壁時刻増分0〜10。9471条件。キュー確認時刻100までの公開は全て取得可能、キュー損失なし、同時刻は公開先行と仮定。公開が100より後で、撮影時刻がhorizon未満なら次回にはpastとなる。キュー確認後の新しい壁時刻でhorizonを再計算すると165条件で見逃し、先に確定したhorizonを維持すると0条件。例えば撮影81、公開101、キュー確認100、計算完了105では新horizon85が撮影を通過する。100時点のhorizon80なら通過しない。これは条件付きの時刻安全性であり、公開遅延が固定遅延を超える場合やキュー溢れには保証なし。公開時刻はdriver受信だけでなくcopy・enqueue完了を含める。horizonとの等号は既存dispatchが許すが、同時刻公開順は実機では保証されないため計測・境界余裕が必要。
別の条件付きモデル: 画像周期33333/100000us、L=10〜50ms、旧/新通知遅延0〜24ms（1ms刻み）。旧通知を受け取った後、新通知も旧のhorizon到達までに公開される条件だけ抽出（3825条件）。最新に置換すると旧の適格通知を3825条件失い、ownerで保持すれば0条件。10Hzでは該当なし。これは全走行の棄却率ではなく、候補の保持だけの反例。worker busy、画像lease寿命、実gyro bracket、姿勢精度は未モデル化。

## 設計案（未実装）
owner tick冒頭にwallを読み、H=min(wall-L,最新の連続gyro時刻)を固定し、その後queueを確認する。epoch/calは取得時のタグのまま。ownerの保留1件とproducerの長さ1 mailboxを分離し、未来の通知は保留を上書きしない。H到達時は期限・busy・履歴を判定してdispatchまたは棄却し、IMU進行を無期限停止させない。保留の期限超過・reset・cal変更・過去時刻は破棄。再送/ACK用既存mailboxとは別物。capture queueは値コピー、画像leaseを保持しないため過去画像の利用可否はexact workerで再確認。producerがepoch/calを一貫して読む方法、ownerの通知処理回数上限、gyro不足時の進行とdrop計数、複数タスクの競合は次のC++/実RTOS試験で扱う。今回の比較からLを50msに選ぶことはしない（既存50ms壁期限を使い切るため）。

## 資源（理論・仮定）
通知5×uint64=40B、queue 1件+owner保留1件で主要値領域80B（StaticQueue_t、handle、valid、alignment、stack別）。追加画像0B。30Hz・send/receive各1コピーで2400B/s、保留代入をもう1回と数えると3600B/s。1画像当たり同期・比較1000cycleを仮定すると30Hz/480MHz=0.00625%（両コア合計、実測でない）。姿勢演算追加なし、精度は観測欠落・時刻誤差の実測で評価。固定horizonの計算はO(1)。既存firmware/CI/基本方針を変更しない。ローカルgit DNS失敗、GitHub連携使用。新JSはV8実行済み、Node CLI/CI/実機未検証。

## 次
producerの取得時タグの同期契約と長さ1静的queue、owner保留管理をC++で実装・回帰。固定horizon順序をownerに統合し、通知駆動・遅延姿勢の高周期予測、長時間雑音付き3D評価を進める。
