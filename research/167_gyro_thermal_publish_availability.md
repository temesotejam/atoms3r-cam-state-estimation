# 167: 通常advance間の有効姿勢保持と鮮度・失効境界

2026-12-28 JST。開始main 71c2cc52e4a5478dbbbc83ec5aec8f1fff844054。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、132/165/166、実latch/live mailbox/thermal live outputを確認。166のadvanceは旧公開を毎回消し、計算中のreadを無効化する。132の期限skip/同一標本議論とは異なり、今回は同一世代で未完了の新標本と最後の完了済み標本を分離する可用率評価。基本方針・本番・CIは変更しない。

## 問いと候補契約
通常の連続したadvanceで、最後の正常なpayloadを元のticket/sample時刻のまま保持してよいか。最新sampleの有効性と、期限内の完了済み過去sampleを別のAPI状態として返す（最新と偽らない）。新結果が失敗した場合は成功値を消す。gap/close/rebase/anchor/厳格温度品質悪化などの失効イベントで即時消去し、generationを切り替える。現行166の一回消費・最新ticket照合は変更せず、独立保持候補の読取を別扱いとする。遅延した旧結果を新規採用しない。遅延結果が運動gap等を示す場合は単なる古い計算失敗と区別し、別の失効イベントとして通知する必要がある。既取得copyは取り消せず、制御commitのTOCTOUは残る。厳格温度とgapの実際の通知遅延・証拠検証はモデル外。

## 合成試験
`node tests/clone_thermal_publish_availability_model.js`。同一JS関数をV8で実行（Node CLI未実行）。IMU/advance 200/400Hz、完了遅延0/250/750/1500/2400/2600/4900/5100us、age上限2.5/5/10ms、1kHz reader位相0..900usを100us刻み、100ms評価窓（100msのwarmup）。通常、150ms gap、150ms strict温度悪化（両者175msに検証済みfull anchorを仮定）、150ms標本の計算失敗を比較。各時刻は失効→advance→完了→read順。独立並列完了の仮想モデルであり、実際のownerスケジューリングを測っていない。gap/thermalの間は両方式とも無効。新標本によるgeneration変更はしない。失敗は最新ticket結果に限り旧値も無効にする。

1920条件、192000 reader slots、472140 assertions PASS。旧完了棄却34800（warmup等含む）、故障区間25425読取で両方式無効を検査。正常系は閉形式と照合。以下は10ms期限、10位相平均、各行1000読取。

| advance Hz | 完了遅延 ms | 現行相当 | 保持候補 | 保持の最大age ms |
|---:|---:|---:|---:|---:|
| 400 | 0.25 | 88% | 100% | 2.7 |
| 400 | 0.75 | 68% | 100% | 3.2 |
| 400 | 1.5 | 40% | 100% | 3.9 |
| 400 | 2.6 | 0% | 0% | 0 |
| 400 | 5.1 | 0% | 0% | 0 |
| 200 | 0.25 | 94% | 100% | 5.2 |
| 200 | 0.75 | 84% | 100% | 5.7 |
| 200 | 1.5 | 70% | 100% | 6.4 |
| 200 | 2.6 | 48% | 100% | 7.5 |
| 200 | 5.1 | 0% | 0% | 0 |

等周期T、完了遅延D<T、連続位相一様、期限Aの理論値: 現行の有効率 max(0,min(T,A)-D)/T、保持候補 max(0,min(T,A-D))/T。端点を含む離散位相は丸め差がある。十分長い期限なら保持の可用率は100%に近づくが、sample ageは最大T+D近傍に増える。D>=T（同時刻はadvance先）の場合は最新ticketを一度も完了できず、保持も改善しない。これは処理時間上限・deadline skipや有界coalescingが別に必要な反例で、遅い処理の無条件採用はしない。

## 精度・資源
例えば400Hz、D=1.5ms、100deg/sなら、保持時のsample age最大約4msは最新時刻との姿勢差最大約0.4deg相当（一定角速度・外挿なし、推定誤差は別）。200Hzなら約6.5ms/0.65deg。用途ごとのage上限で採否を決定し、予測による補償は別の検証対象。既存ThermalLiveOutputは158のPC sizeof 72B、PoseQualityTicketは166で32B。単純に独立コピー1組追加なら104B（型alignment/有効flag/lock除外）、画像追加0B、動的確保不要、O(1)。既存mailboxを活用できれば重複payloadを削れる。仮に追加の読取検査・copyが200cycles、1kHzなら2core全体0.0417%、400Hz公開側も200cyclesなら計0.0583%。CPU時間・ESP32 ABI・ロック待機は実測なし。利用直前に元sampleのage、軸mask、epoch/revision/generation、strict品質を検査する。通知前に読んだ過去値と真の物理故障を区別することはできない。

## 一次資料・次
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （2026-12-28確認、240MHz dual core）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （us時間分解能・callback遅延）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/71c2cc52e4a5478dbbbc83ec5aec8f1fff844054/include/clone_thermal_quality_latch.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/71c2cc52e4a5478dbbbc83ec5aec8f1fff844054/include/clone_live_snapshot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/71c2cc52e4a5478dbbbc83ec5aec8f1fff844054/include/clone_thermal_live_output.hpp
次: 161 C++回帰、保持候補の別APIと実payload/latchの固定容量接続、失効・copy競合・期限skipをC++回帰、実FIFO/RTOS/ESP32 buildと計測。今回実機未接続、C++未実行、CI未実行。保持候補は未採用。
