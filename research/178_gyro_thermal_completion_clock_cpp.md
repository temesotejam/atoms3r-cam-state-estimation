# 178: 完了時計注入C++とduplicate preflight

2026-12-28 JST。開始main fd20969f6e189e0eb5e1f4d87f06f07c36c054e2。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、177報告、実quality/retained latch・slot・snapshot・176 adapter/回帰を読んだ。基本方針・本番firmware・CIは変更しない。

## 実装
- quality latchに副作用なし canPublish(ticket) を追加（open、exact match、未consume）。従来buildAndPublishもこれを使い、閉鎖/旧/duplicateでbuilderを呼ばない。品質不良を事前にskipして失敗barrierを消さない。
- slotの buildAndPublishTimed は同一の単調時計からbegin/endを取得。負値または標本より前のbeginはbuilderなしで現在ticketの失敗をconsume。builder失敗、end逆行、信頼builder内ticket/builtUs不整合も失敗consume。正常候補のbuiltUsのみendに更新し、既存publishの独立gyro/thermal期限・数値・品質検査を使う。sample/observed時刻は不変。
- 実snapshot builderへ接続する buildAndPublishTimedRetainedThermalPose を追加。旧論理時刻APIは残す。adapter本体の全依存ビルドは未実行。
- 同一serialized owner、非再入、同じ時計domain、signed int64_t usを前提。endはbuild直後の観測時刻であって公開線形化時刻ではない。deep sleep/reset後の旧owner隔離は別課題。

## ホスト検証
tests/clone_thermal_completion_clock_host.cpp。実quality/retained latch・slotと96Bのshape-compatible fixture。元3 headerを手元へ転記しGit blob SHA一致を確認、変更後2 header・未変更retained latch・testもGitHub再取得で同一blobを確認。
- g++ -std=c++11 -O2 -Wall -Wextra -Werror、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie。両方PASS。
- 13,500直積条件（begin負/標本前/正常、duration逆行/正常/期限またぎ、独立gyro/thermal期限、温度lag、current/duplicate/old/closed/stale、builder正常/失敗/不整合）。
- stored 177、invalidated 5,223、rejected 8,100。builder 3,240、時計読取8,640。preflight拒否8,100条件では両方0。追加duplicate試行では時計・旧API builder 0。INT64_MAX境界の別1試験PASS。失敗後の既存保持失効と旧/duplicateの保持保護、出力不変も照合。
- 異常を多く含むfixtureの決定論的結果であり実機の成功率ではない。実history replay、176全回帰、実時計・RTOS並行処理、角度精度、ESP32-S3/CIは未検証。

## 資源
PC sizeof slot=144B、fixture=96B。永続メンバ追加なし、時計値2個で論理16B（stack実測ではない）、画像バッファ追加0B、動的確保なし。追加gate O(1)、replay自体O(N)。2時計読取+検査300 cycles仮定、400Hz×300=120,000 cycles/s、240MHz片core0.05%、2core全体0.025%。実cycleではない。不要replay 40回/s×2.6msのCPU占有を仮定した削減余地は全体5.2%（177例）。期限再検査によって角度計算は変化しないが利用率低下はあり得る。計測値は実機で取得する。

## 出典
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html （2026-12-28再確認。esp_timer_get_time は起動後us、deep sleep後ゼロ。現行説明は固定SDKのcycle数を保証しない）
- https://docs.m5stack.com/en/core/AtomS3R-CAM
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fd20969f6e189e0eb5e1f4d87f06f07c36c054e2/research/177_gyro_thermal_completion_clock.md

次: 実history/snapshot adapterをinstantiationして176回帰を実行、owner寿命nonce、161回帰、168独立coalescing、RTOS/ESP32/CI/実機。ローカルgit接続はDNSエラー。連携経由で更新。
