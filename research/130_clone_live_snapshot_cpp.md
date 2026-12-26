# 130: 固定容量live snapshot mailboxとreader鮮度検査

2026-12-26 JST。開始main f1faca6d977d632893acd8fdefcd334769512a3c。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、129、live output、capture spinlock、owner診断、CIを確認。

## 前回CI
修復後CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51869330335 の24/24 jobs successを確認。host log: 2400 replay pairs、bias change 2395、max discrete double error 5.61934699e-07 rad（約0.0000322度）、output 64B。合成離散参照との数値差であり実機精度ではない。

## 問いと実装
1 producer / 複数readerが姿勢、epoch、revision、時刻、validを混ぜずに取得できるか。clone_live_snapshot.hpp は固定長value一個と独立lockだけを保持。lock内はコピーのみ。readerはlock解放後の同一単調時計でageを再計算、期限超過・未来時刻・maxAge=0・期待epoch不一致・invalidを棄却。失敗はzero初期化の値＋読取status、古い姿勢は返さない。expectedEpoch=0は世代未指定。resetをまたいで利用する権利を保証しない（コピー後にresetが起きうる）。producerは成功も失敗も公開し、ownerでreset/replay/publishを直列化する。カメラgateとは独立mux、内部RAMに固定配置、task contextのみ。実姿勢融合loop未接続。

## ホスト検証
ローカルgit DNS失敗。新規mailboxとtestをg++ 14.2 C++11 -O2 -Wall -Wextra -Werror -pthread、別途 -O1 -fsanitize=address,undefined で各実行。元のCloneLiveOutputの型・enum・valid()のみを手動転記した最小ヘッダfixture（本来の依存ヘッダ全体ではない）。各100000書込、3 reader計300000読取、混在0、境界・無効化・64bit上限・時計callback内再公開を通過。通常284749 valid/15251 invalid、sanitizer 231469 valid/68531 invalid（スケジューリング依存、発生確率ではない）。PC sizeof value 64B、mutex込みmailbox 104B。TSanなし。実repoヘッダで同じ試験をCIへ追加し、実IDF spinlockをowner_queue_smokeの単一task境界診断に接続（新target build/実行未確認）。
ローカル新規ファイルのgit blob SHA: header 905423e154549bbaf389ee5331198aedd8b3c64c、target fb056cb4c7fa36962c79dfbc777836f0d18f07d1、test 18beea8431ec4ed5e75c0501bc51178afb881034。

## 資源・精度
64B value+portMUX（target sizeof未測定）、局所copy/返却値のstackは実測待ち。追加画像/履歴/本番taskなし。200Hz公開+1000Hz読取で1200 lock区間/s、76.8kB/s payload、各1000cycles仮定なら240MHz×2の0.25%（片core0.5%）。1区間4.17usは競合なしの仮定であり、最大割込み遅延やCPU実測ではない。姿勢演算・共分散・位置推定を変更しない。期限棄却率、ロック待ちp99/maxを測る必要あり。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/freertos-smp.html#critical-sections
- https://docs.m5stack.com/en/core/AtomS3R-CAM
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/f1faca6d977d632893acd8fdefcd334769512a3c/include/clone_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/f1faca6d977d632893acd8fdefcd334769512a3c/include/clone_capture_tag_freertos.hpp

## 次
新CI確認、実owner loopの成功/失敗両方の公開とepoch reset連携、実2core reader診断、200Hz出力・履歴不足率・長時間雑音付き3D比較へ進む。実機未接続、基本方針と本番firmwareは維持。
