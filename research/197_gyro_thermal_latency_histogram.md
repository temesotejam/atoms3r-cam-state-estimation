# 197: 固定容量の遅延ヒストグラムを2core診断に接続
2026-12-29 JST。開始main 722095d691b0279ce00889182f0a28d07cf2a39d。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#196、実cross-core probe、platformio/CIを確認。#195のpush runsは再確認時0件だが、#196のrun 52471891308 は全27 jobs success（pose-use-cross-coreもsuccess、実行ではなくビルド）。https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52471891308

## 問いと実装
平均・最大のみではp95/p99、camera負荷の集中による尾部の変化が見えない。15個の有限上端 0,1,2,4,8,16,32,64,128,256,512,1000,2000,5000,10000 us とoverflowの16 binsを用いる。上端含む、前端含まない整数区間（最初は0のみ）。二分探索最大4比較、uint32_tカウンタ飽和時にfalse、ヒスト全件数はuint64_tで和。空分布の分位は未定義。nearest-rank ceil(p*N) の累積件数から所属区間を報告し、bin上端を点推定や実測値と呼ばない。overflowには有限上端がない（別のmaxが有効なら上限に使用可）。
各workerがslot開始遅延 t-release と応答 finish-release を各claimed枠で記録（rejectも含む）。slotはfirstUsの共通格子を参照し、timerの実際の通知予定時刻とは異なる。skip枠の時間は記録せず、分母slotsの成功率/欠落率を別に維持。wait/holdは各lockを記録し、worker単独writerのためbin更新をunlock後へ移動。既存wait/hold timestampを再利用し、追加clock readなし。holdはunlockと最後の統計更新を含まず、waitはpreemptionも含みうる。応答timestampの後のヒスト集計はその応答には含まれず、次周期等への影響はありうる。計測終了後にタグ付き16 binsを出力し、hist count=claimedまたはlocksを検査可能にする。5秒・有限枠なのでカウンタ飽和は生じない。合成診断の既存4分類、基本ファーム、推定器は変更しない。
ESP-IDF v4.4.7 のESP_TIMER_TASKは共通taskによるdispatch、他の高優先度taskによる遅延がある。1us分解能は期限保証ではない。https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html

## ホスト実行と資源
g++ C++11 -O2 -Wall -Wextra -Werror、-O1 -g -fsanitize=address,undefined で両方PASS。0..20000usとUINT64_MAXの20002件を線形参照分類と照合、飽和境界2記録、1000件の分位fixture（100us 989件、700us 10件、12000us 1件）を確認。p95は(64,128]、p99は(512,1000]、maxはoverflow。p99を1000usと断定しない。PC sizeof 64B。実行対象のGit blob header 4b6aa95965c3e7afd204f76327ab273132b6c9ee / test b03bf657ae08a65a13cd2e49ff994cf4300ef4d9。
4 metrics x 2 workers x 64B=512B追加カウンタ（256B static lock stats、256B worker stack合計、ABI padding/実stack high-water/Flash LUT別）。比較のため全samplesをuint32_tで保存するなら5s、7000 claimed＋17000 locks、各2 metricsで最大48000 values=192000B。理論容量比375:1（集計のみ、時系列/厳密分位は失う）。1s最大 2*(1400+3400)=9600 record、仮に50/100/200 cycles/recordならdual 480MHz全体0.10/0.20/0.40%、実機未測定。コピー/出力/OS等除外。追加画像buffer 0B。角速度10rad/sの未補償遅延が512..1000usなら約0.293..0.573度回転（推定誤差とは異なる）。
ホスト実行は新規header/testのみ。cross-core integration未ビルド、CIへ新規testと#196 Nodeモデルを登録した。実RTOS/実camera/姿勢真値・精度未検証。既存の独立timer位相は未固定、最終Serial出力が相手の最終処理と重なる可能性あり。カウンタ分布は時系列・位相を復元しない。次回はCI確認、出力前の両worker終了同期と位相・capture→commit計測、実camera取得のみ/共有走査の比較envを進める。
