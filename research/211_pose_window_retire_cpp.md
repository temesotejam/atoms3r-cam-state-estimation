# 211 固定容量C++11の鮮度・停止要求・退役ACK
2026-12-30 JST / 開始main 0434f6506fa5d9d6fa5b59577ab5f1508dd7f9fe

## 問いと実装
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#210実モデル、#209 close/split実ヘッダ、既存CIを確認。#209最終commitへのpush run照会は空配列で成否未確認。#210の有限run契約を独立C++11 wrapperにする。既存firmwareは変更しない。
単一ownerのbeginは32bit stateのCASでBusyを予約し、requestStopは同じwordのRMWでStopを立てる。Stopが先なら新規予約は拒否、予約が先ならcomplete/abandonのみ許可。completeは実PoseWindowCloseへ記録してBusyを解除、abandonは予約slotを再利用せず後続closeでmissing計上。ownerのみretireし、Busyがないことと確定horizonを検査してからadvance、release ACK。supervisorはacquire ACK後に非atomic累積値を読む。callerがelapsed complete-window horizonを供給する契約で、予約した部分窓は末端まで確定を待つ（未来の窓を数えないため）。API自体がtargetと実時刻の対応を検証するわけではない。ACKは論理退役であり、RTOS task join・reader寿命終了・物理効果停止の証明ではない。
readerはStopを前後で検査、共通run epochから100ms窓を導出、直前窓のhealthyのみ候補許可。2時刻が同一窓でなければ拒否。負epoch/逆行/有限run外を拒否。TOCTOU、読取後の停止、chunk lease、現在のdeadline達成は別の契約。stop後も外部join前にobjectを破棄しない。RMWを使うため#206の単純load/storeの機械語結果をそのまま転用できない。

一次資料: ESP-IDF 4.4.7 timer https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html 、C++11後の公開作業草案N3337 §29.3 https://timsong-cpp.github.io/cppwp/n3337/atomics.order 、§1.10 https://timsong-cpp.github.io/cppwp/n3337/intro.multithread 。外部コード転用なし。

## 実ホスト回帰
取得した依存をPC上に再現しgit hash-object一致: close 8d3bd3cb7b2a24bd0ebe939735b1188dd61abf7e / split 1c3732fd35f97109c8f5b218948f2f99651691aa。g++ Debian 14.2.0 C++11 -O2 -Wall -Wextra -Werror -pthread および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie で各PASS。実wrapper blob df20937a1a96f22325f83be95c5df7ddbaa7671e、test blob 8c917fe9d848d8af21846337eff834e11dfbe06b。
各実行: 2700時刻/報告条件（独立interval oracle、許可20）、64停止/放棄/late条件、実2threadの停止と予約2000試行（半数は予約先行を強制、今回両buildで予約先行1000、残り1000は停止先行）。ACK前の累積値公開なし、ACK後累積値不一致なし。reader読取途中の停止と負epochも別途検査。4slot/窓の縮小fixtureであり400Hz/1kHz実運用ではない。ASan/UBSanはデータ競合証明ではない。TSan/弱順序モデル/ESP32未確認。CIへ#210 JSおよび通常・sanitizer試験を登録したが新CI成否未確認。

## 資源と代償
PC sizeof wrapper 56B / close 48B、+8B/worker、2worker +16B。PCで32bit atomic lock-free。追加画像buffer0B。1slot開始CAS+終了fetch_and、成功slot計1400/s仮定でRMW 2800/s。仮に50〜200 cycles/RMWなら480MHz合計の0.0292〜0.1167%（state load、clock、既存集計、競合、OSを除く理論値）。O(1)状態管理だがRMW実装の再試行上限やtarget WCETは保証しない。画像開始候補の厳格化は観測頻度低下の可能性あり、姿勢精度改善は未測定。runは最大204.7s、同一objectのreset不可。

## 次
ESP32-S3 RMW逆アセンブル/競合計測と有限診断への接続前に、より低頻度の停止チェック方式との比較、elapsed horizonの時計束縛、独立reader退役・長時間epochを検討。#207 telemetryオン/オフ比較、最低視覚観測頻度とchunk lease、実機計測。既存基本方針・本番firmware不変。
