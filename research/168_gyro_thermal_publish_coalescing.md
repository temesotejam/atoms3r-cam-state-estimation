# 168: 過負荷時の独立完了snapshotと有界coalescing

2026-12-28 JST。開始main 2df3fd08de3d9b4124d2013967abc65cff6e3fbc。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、166/167、実quality latch・thermal live・mailboxを確認。132/133の周期skipとは異なり、今回は新規IMU標本が計算中に到着しても、同世代の完了済みsnapshotを期限付きで採用できる条件と資源を比較する。基本方針・本番・CIは変更しない。

## 仮説と前提
167はD>=Tなら最新ticket照合で全棄却。単一の独立publication workerが開始時の不変snapshotを保持し、同世代・単調sample・期限内のみ採用する方式なら飢餓を避けられる可能性。元sampleを再刻印しない。新しいsnapshotは単一の最新slotに上書きし、workerは1 jobのみ、待ち行列を増やさない。最小起動間隔Pで負荷を制限する。これは166の最新ticketを緩める提案ではない。canonical IMU積分・校正・品質失効は別のownerで全標本処理済み、workerはread-onlyの公開用計算でありowner状態を書き戻さない。新標本が欠落した場合には別途失効させる。積分本体の標本間引きは禁止。実history/anchorの不変copy、転送コスト、非同期障害の通知、並行commitは未実装。遅れたjobが新規faultを発見する場合は、単純な旧結果棄却とは別の失効経路が必要。

## 実行と結果
tests/clone_thermal_publish_coalescing_model.js の experiment をV8で直接実行（Node CLIでは未実行）。100us固定tick、500msの合成走行（最初100ms除外）、200/400Hz canonical標本、worker占有時間0.5/1.5/2.6/5.1/12ms、起動間隔0/5/10ms、鮮度5/10ms、1kHz読取10位相、通常/gap/rebase、latest/completed方式を比較。gap/rebaseでは250ms失効、300msで独立の完全な再anchorを仮定。角度は100deg/s一定の理想reference（gap中も真値生成を継続）であり、欠測中の推定成功を意味しない。イベント順は失効→標本→完了→起動→読取。単一worker、入力処理は別で瞬時という理想条件。

3600条件、1,440,000 reader slots、1,575,488 assertions PASS。失効区間120,000読取全無効、旧世代job完了1040件拒否。全canonical標本の積分回数と元sample角度を確認。以下は400Hz/鮮度10ms/通常、位相合計4000読取、workerがCの全時間をCPU占有すると仮定した片core負荷。公開Hzは採用された完了数で、読取が有効なこととは別。

| C ms | P ms | 最新照合＋保持 有効率 | 完了方式 有効率 | 完了方式 公開Hz | worker片core占有率 |
|---:|---:|---:|---:|---:|---:|
|1.5|0|100%|100%|400|60%|
|1.5|5|100%|100%|200|30%|
|2.6|0|0%|100%|385|100%|
|2.6|5|0%|100%|200|52%|
|2.6|10|0%|75%|100|26%|
|5.1|0|0%|74.125%|195|100%|
|5.1|10|0%|50%|100|51%|
|12|0|0%|0%|82.5|100%|

C=2.6ms/P=5msの最大有効sample ageは7.5ms、100deg/sなら最新姿勢との差0.75deg相当（外挿なし、他の推定誤差除外）。P=0の100%占有は他処理余力の目標に反する。P=5msでも2core全体26%相当であり、カメラ併用の発展目標20%をworker単体で超える。P=10msは13%相当だが読取有効率75%に低下。C=12msは期限10msを単独で超え、採用された完了があっても有効読取0。従って単に古い完了を許容するだけで高周期・低負荷を達成できない。C短縮と鮮度に基づく負荷制御が先。

## 実装境界・資源
独立最新slotと実行中slotを各104B（ThermalLiveOutput 72B + ticket 32Bの既報PC型サイズ）とすれば208B、完了保持slotを別に置くならさらに104B、計312B＋管理/同期領域の概算。canonical状態の不変copyがこれに収まる保証なし。履歴copy・stack・同期コストは別。追加画像0B、固定容量、起動判定O(1)。単一workerのCがCPU実行時間なら平均片core負荷は概ねC/max(C,P)以下（境界/待機等除く）。実ESP32のC、メモリ、同期、p99は未測定。旧copyの取消はできないため、利用時の世代再照合は必要だがactuator commitの原子性は別途必要。最新ticketを使う現行コードは保持する。

## 一次資料
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （2026-12-28確認、240MHz dual core）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （遅延callback、skip_unhandled_events。タイマーcallbackの間引きはIMU FIFO欠落を復元しない）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2df3fd08de3d9b4124d2013967abc65cff6e3fbc/include/clone_thermal_quality_latch.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2df3fd08de3d9b4124d2013967abc65cff6e3fbc/research/167_gyro_thermal_publish_availability.md

次: 161 C++回帰、167の保持API実装、独立snapshotの不変性とcopy費用の計測、owner失効/旧copy競合、実FIFO/RTOS/ESP32 build。今回は実機未接続、C++/CI未実行、候補未採用。
