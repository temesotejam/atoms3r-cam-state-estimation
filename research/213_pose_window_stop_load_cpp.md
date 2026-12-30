# 213 単一ownerの毎周期stop loadと退役ACK C++11
2026-12-30 JST / 開始main 483b8cea2591f84add315925678afcd518b1b43d
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#212、#211実wrapper、close/split、CIを確認。#211 push workflow照会は空配列（成否不明）。

## 問いと契約
#212のK=1案を独立クラスPoseWindowStopLoadで実装。単一・非再入ownerのみbegin/complete/abandon/retireを呼ぶ。stopは単調な32bit SC store、beginはSC loadを論理予約点とする。busy/nextはowner私有。予約後の停止要求は既予約処理の完了/放棄を許す。SC順序は物理開始時刻や停止伝播時間の上限を保証しない。requester/readersの寿命は外部joinまで維持。stopの複数requesterは同じ1を書く。ACKを別wordへrelease storeし、acquireで確認したreaderだけ非atomic累積値を読む。ACK以後のledger更新を禁止。既存RMW型を残す。外部busy観測や複数owner・再入には適用不可。eligibleは前後のstop/時計判定を維持し、画像処理開始後のlease保証は提供しない。elapsed horizonは依然caller契約。

一次資料: C++ N3337 https://timsong-cpp.github.io/cppwp/n3337/atomics.order および https://timsong-cpp.github.io/cppwp/n3337/intro.multithread （SC順序とrelease/acquire）。GCC https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html （対象依存のatomic実装）。ESP-IDF https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/memory-types.html （内部DRAMと外部RAMの区別）。外部コード転用なし。内部DRAM配置を候補としPSRAM同等性を仮定しない。

## ホスト実測
実close/split blob 8d3bd3cb7b2a24bd0ebe939735b1188dd61abf7e / 1c3732fd35f97109c8f5b218948f2f99651691aa 一致。g++ C++11 -O2 -Wall -Wextra -Werror -pthread、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie で実行（各timeout 30s）。両方PASS。
- 2112決定的条件（旧型と新型それぞれ実行）：slot 0..31、完了5分類/放棄、stop前後、退役horizonを列挙。欠落/late oracle一致。無効分類、早期退役、重複stop/ACK後更新を拒否。
- 実2thread 600回：begin先行200、stop先行200、順序自由200。両実行ともbegin採用200。自由競合は今回すべてstop先行だったため両順序の自然競合網羅を主張しない。強制順序では両方を検査。ACK前のtotalsは拒否し、ACK後集計一致。
- healthyな論理棄却窓の利用・時計callback中のstop・busy時の再予約を追加確認。
- PC sizeof 新64B / 旧56B、atomic lock-free true。新header/testの実行blob deda5f0b04dbc7f98072e07e90fc36349428f220 / 86bb96144d65ce1644de97cc83e8b323adf02ac7。
- sanitizerはASan/UBSanでありTSan/弱メモリモデルの証明ではない。

## 資源（理論仮定）
通常周期400+1000Hzの制御word操作のみ比較。旧begin CAS 1400/s + complete時busy load 1400/s + fetch_and 1400/s、新begin load 1400/s・通常周期RMW 0。RMW 50〜200 cycles、load 10〜50 cycles仮定、dual 480MHz合計で旧0.03208〜0.13125%（旧busy loadも含む）、新0.00292〜0.01458%。対応する仮定で差は0.02917〜0.11667ポイント。低頻度stop/ACK、ledger、reader、OS、競合、owner private操作の差を除外。PC実測RAM増加8B/worker・16B/2worker、画像buffer 0B、O(1)。姿勢精度の改善は主張しない。実Xtensa命令列、WCET、カメラ併用余力は未測定。

## 次
CIに#212 JSと#213 C++通常/sanitizerを登録。新CI結果未確認。次は固定toolchainで旧RMW/新loadの同一API命令列比較、stop/ACK latency・clock束縛、reader退役、長時間epoch、最低視覚観測頻度とchunk lease、#207 telemetry比較。今回は独立候補のみ、本番firmware・基本方針を変更しない。実機未接続。
