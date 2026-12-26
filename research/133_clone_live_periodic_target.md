# 133: 実FreeRTOS 200Hz/1kHz有限周期診断

2026-12-26 JST。開始main 811c42b63be2d0baec9e266359e54234baa03039。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、132、実history/live output/mailbox/target smoke/CIを確認。132末尾コミットのpush workflowは0件（文書のみの変更はpath filter対象外）。131のCIは132で24成功確認済み。

## 問い
burstではなく別coreで定周期の姿勢公開・読取を行った場合、期限skip、姿勢鮮度、履歴欠落を独立に観測できるか。

## 実装
既存owner-queue-smokeの末尾に有限1秒診断を追加。core1公開5ms、core0読取1ms、共通tick基準を100ms先に設定。configTICK_RATE_HZ==1000かつ32bit tickの場合のみ対応。xTaskDelayUntilの予定tickを基準に、遅延/周期で失った枠を計算して古い枠を破棄。最後の予定枠以降に遅れた場合も有限回数を守る。残留latenessはskip後の予定枠との差であり、絶対遅延を表さない。missed数を別集計。

実CloneGyroHistory、CloneLifecycle、makeCloneLiveOutput、CloneLiveTargetMailboxに接続。合成角速度1.2rad/s、bias 0.2rad/s、35ms遅延anchorの解析姿勢。開始時のみ合成履歴をpreload、以後はpublisher実行時刻を合成gyro時刻にする。独立IMUタスクではないため、publisher停止は同時にgyro欠落になる。60/120予定枠付近に12msのtask delayを注入、maxGap 7ms、maxAge 10ms。実行しなかったgyroを後から捏造しない。実機センサ精度・実独立IMUとの競合は評価外。正常時にのみvalid、失敗もmailboxへ公開。

readerはfreshness・invalid・その他を分離、連続有効読取間の同一sample/変化sampleとrevision変化を記録（全期間の集合uniqueではない）。revisionは診断公開番号であり実視覚補正revisionの代用ではない。初期無効読取を含む。esp_timer_get_timeによるAPI経過時間最大値、残留tick遅延、最大有効ageを記録。測定中Serial出力なし。静的資源は再利用しない。PASSは枠数整合、分類整合、有効値存在等の構造チェックのみ、性能保証ではない。

## 検証と資源
ホストg++ C++11 -O2 -Wall -Wextra -Werrorで周期slot helperと同文の試験を実行、240400条件PASS（period 1/5 ticks、remaining 1..100、late 0..600、通常と32bit wrap、無効引数2件追加）。target task/CIは未ビルド・未実行、実機未接続。ローカルgitはDNS失敗。ヘルパの単体試験は実FreeRTOS schedulingの検証ではない。
予定公開200、読取1000。1操作1000 cycles仮定でmailbox共有だけ2core全体0.25%、最大15 replay区間×200Hz×1000cyclesなら別途0.625%。合計0.875%の仮定試算、OS/履歴scan/計測等は除外。追加診断reader stack 4096B、TCB・semaphore・mailbox・stats等は別、画像buffer追加0。本番には追加なし。精度の実測なし。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html
- https://docs.m5stack.com/en/core/AtomS3R-CAM
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/811c42b63be2d0baec9e266359e54234baa03039/src/owner_queue_smoke.cpp

次: CI確認、実機ログを取得するまで実行結果を主張しない。独立IMU acquisitionとowner統合、長時間3D合成精度評価、CPU余力を優先。基本方針・本番・履歴容量は変更なし。
