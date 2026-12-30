# 214 停止管理RMW/loadの同条件codegenプローブ
2026-12-30 JST / 開始main 4f9f2061494f8e32647c1c2906abbbc2fd26a372

## 問い
#213のstop load候補は、実際のコンパイラ出力でも通常周期のRMWを除けるか。命令数/コードサイズとCPU時間は別指標とし、stop/ACKの稀な経路も分離する。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#213、旧/新実header、#206 atomic probe、platformio.ini、CIを確認した。既存estimatorや#206診断は変更しない。

一次資料: GCC atomic builtins https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html （target依存のpatternと外部routine、SC）。ESP-IDF ESP32-S3 DRAM配置 https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/memory-types.html 。CPU cycle count https://docs.espressif.com/projects/esp-idf/en/release-v6.1/esp32s3/api-reference/system/misc_system_api.html （coreごとのcounter、実測では同一coreに固定）。後者は現行公開資料であり固定Arduino環境でAPI互換性未確認。プロジェクトの固定platform espressif32@6.7.0、PlatformIO Core 6.1.18を維持。外部コード転用なし。

## 方法
実header blob: split 1c3732fd35f97109c8f5b218948f2f99651691aa / close 8d3bd3cb7b2a24bd0ebe939735b1188dd61abf7e / retire df20937a1a96f22325f83be95c5df7ddbaa7671e / stop load deda5f0b04dbc7f98072e07e90fc36349428f220 とホストコピーのgit hash-object一致。
tests/pose_stop_codegen.cpp は40/100 ticks、50 windowsで両型のbegin/complete/stop/retire/ack/sizeofをextern C noinline/noclone/used wrapperにする。計24 symbol。引数は実行時入力。object全体のrelocation付き逆アセンブルを残してwrapperの外部callを見落とさない。
host: g++ 14.2.0 (Debian 14.2.0-19), -std=c++11 -Os/-O2 -Wall -Wextra -Werror -ffunction-sections -Iinclude -c、objdump -drC、nm -S --size-sort --radix=d。実行用は -DASE_CODEGEN_HOST_SMOKE、別途 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie。3ビルドともPASS。各ビルドで4 worker×50窓、合計13800 record（各40tick型1950、100tick型4950）、各worker50欠落/50late、最後のin-flight stop後の早期ACK拒否、退役後の予約拒否を確認。単一threadのみで競合試験ではない。実行済みsource blob 1747b874e8584d613bbb2e59f2e3329f9f408524。

## ホスト実測（x86-64、ESP32-S3ではない）
通常経路の旧beginは lock cmpxchg、旧completeは lock andl、新begin/completeにlock付きRMWなし。新stopのSC storeはメモリxchg（x86の暗黙LOCK）となる。従って「全経路RMWなし」とは言えない。新stopの低頻度コストも別途測定する。
nm wrapper bytes（call先を含まない、全Flash消費量ではない）:
|opt|ticks|旧begin/complete|新begin/complete|
|---|---:|---:|---:|
|Os|40|38/42|41/40|
|Os|100|38/42|41/40|
|O2|40|51/462|51/462|
|O2|100|51/454|51/454|
-Osでは共通ledger関数がout-of-lineなのでwrapperだけのサイズ比較は不十分。RAM sizeof旧56、新64 B（両周期）で+8 B/worker。通常経路のRMW削減がコードサイズ削減を保証しない。姿勢精度については評価なし。

## Target gate / 理論
手元にxtensa-esp32s3-elf-g++/pioがなく、GitHubへの直接git接続はDNS解決不可。GitHub connectorで書き込み可能。CIの既存pose-window-atomic-probeジョブに固定platformが導入するcompilerを使用した独立object生成を追加（-Os/-O2、-ffunction-sections、-mlongcalls、-mfix-esp32-psram-cache-issue）。compiler version、24 symbolの存在、nm、objdump -drCをログ化。これは同条件の独立object比較であり、Arduino firmwareの全flags/LTO/link済み命令列やCPU実測と同一とは主張しない。新CI未確認。#213最終mainのpush runは空（索引のみ変更でworkflow path filter対象外）。
400+1000 Hzの通常経路の平均差d cycles/slotなら、2core 480MHz正規化で100*1400*d/480e6 %ポイント。0.1ポイント削減に平均342.86 cycles、1ポイントに3428.57 cycles必要。#213仮定（2RMW相当50〜200 cyclesずつ、共通loadを相殺）なら0.02917〜0.11667ポイント。片core 1kHzなら同差で0.04167〜0.16667ポイント。仮定であって実測ではない。O(1)、画像buffer増0。新旧とも停止検出の物理上限、画像leaseを保証しない。

## 次
新CIログからXtensaのs32c1i/memw/call/再試行経路を比較し、内部DRAM・固定core/clockのcycle測定で通常/窓境界/stop/ACKを分離する。割込み・他core競合によるp99/maxと停止遅延を評価。効果が小さいなら過度なmicro最適化を打ち切り、#207 telemetry-onlyと最低視覚観測頻度/lease、時計束縛、長時間epochへ進む。基本方針、本番firmware、既存baselineは変更しない。実機未接続。
