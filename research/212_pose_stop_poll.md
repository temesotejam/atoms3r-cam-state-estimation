# 212 停止確認の低頻度化と単一owner load案
2026-12-30 JST / 開始main ccfa5b1036da62e627bd84845637ac5756fbc564
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引末尾、#211実wrapper、#209 close、#206 atomic probe、PlatformIO/CIを確認。#211最終commitへのpush run照会は空配列（成否不明）。

## 問い
#211は毎slotのbegin CAS、complete/abandon fetch_and、合計2800 RMW/s（400+1000Hz）でstopと予約を同一wordに順序付ける。ownerが真に単一・非再入であり、外部からbusy状態を使わず、停止要求が単調かつresetなしなら、requestとACKをそれぞれatomic wordに分離し、ownerは各beginでseq_cst request loadを行い、そのloadを論理予約点とする案がある。busy/next/ledgerはownerのみ操作、stop requesterはrequestへのtrue storeのみ、ownerがin-flight終了後にrelease ACK、supervisorはacquire ACKを確認後に累積値を読む。readerは従来同様にrequestと窓鮮度を前後確認。予約点の後にstopが来れば物理処理開始がstopより後でも論理上のin-flightとして完了/放棄可能。外部が予約状態を観測できる契約や複数ownerには同等ではない。ACK後のobject寿命は全reader/requester joinまで維持。弱いmemory orderへ変更しない。これは設計案でC++未実装、既存契約の変更なし。

一次資料: C++ N3337 [atomics.order] https://timsong-cpp.github.io/cppwp/n3337/atomics.order 、[intro.multithread] https://timsong-cpp.github.io/cppwp/n3337/intro.multithread 、GCC atomic builtins https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html 、ESP-IDF v4.4.5 SMP https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html 。ISAのCAS提供とstd::atomicの実際の命令列・WCETは別。PSRAMでの同等動作を仮定せず、状態は内部DRAMを候補にする。外部コード転用なし。

## 合成モデル
tests/pose_stop_poll_model.js のexperiment本体をV8で実行。400/1000Hz、K=1,2,4,10周期ごとにstop確認。25us格子のstop位相、同時刻の前後を全列挙（計4760条件）、理想周期・単一owner・非再入・処理は次slot前に完了の仮定。算術oracleと照合しPASS。3640条件で毎周期確認より余分な論理予約が発生（試験集合の件数で実機発生率ではない）。
| K | 最大追加予約/worker | 400Hz最大検出遅延ms | 1kHz最大検出遅延ms | 両worker確認/s（定常） |
|---|---:|---:|---:|---:|
|1|0|2.5|1|1400|
|2|1|5|2|700|
|4|3|10|4|350|
|10|9|25|10|140|
追加予約最大K-1、検出最大K*T（理想scheduler条件）。pollが停止している合成反例24件ではこの時間上限を全て超える。ACK遅延の上限ではない（既予約処理終了、elapsed horizonの確定、RTOS遅延、reader寿命は別）。K>1は#211の停止契約を意図的に緩めるので既定候補にしない。K=1のsingle-owner loadでRMWを除く方向を優先。

## 資源と精度
#211 2800 RMW/s、50〜200 cycles仮定で2core 480MHz合計0.0292〜0.1167%。毎slot loadのみ1400/s、仮に10〜50 cycles/loadなら0.00292〜0.01458%（全て仮定、既存ledger・reader・stop/ACKの低頻度store・OS・競合を除く）。K=4は350 loads/s、同仮定0.00073〜0.00365%だが停止後の追加予約最大3件/worker。絶対削減幅は小さく厳格な停止を犠牲にする根拠なし。request/ACK 2wordとowner busy 1wordなら現行1word比最大+8B/workerの設計上の概算（alignment/配置次第）。追加画像buffer 0、O(1)、姿勢精度・視覚観測頻度・実機CPU未測定。毎slot load案の同等性は実際のC++ API/並行テストで確認する必要がある。

## 次
#211の実RMWおよび毎slot load候補のXtensa逆アセンブルと競合計測、単一owner wrapper C++回帰、elapsed horizon時計束縛、長時間epoch、reader退役。#207 telemetry比較・最低視覚観測頻度・chunk lease・実機計測。今回は合成モデルのみ、Node.js/CI/target未実行。本番firmwareと基本方針は変更なし。
