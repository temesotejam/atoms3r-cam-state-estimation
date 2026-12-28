# 166: 固定容量C++公開品質latchと標本ticketの一回消費

2026-12-28 JST。開始main 98541099c5cb0c7670f2c12d8ba5e9a7cb3a7e9b。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、158/164/165、実live snapshot/thermal live/owner rebaseを確認。基本方針・本番・CIは変更しない。

## 問いと設計
165の独立JS契約をC++11のowner専用固定容量部品にする。既存mailboxはコピーの鮮度検査のみで、epoch任意・generation非照合。thermal liveの局所成功と過去のgapによる軸品質を分離する。close/gap/rebase/anchorでgenerationを更新し、epoch/revision/generation/sampleUsの4項を照合する。advanceは厳密単調時刻のみ受理し旧公開を消す。1 ticket 1結果とし、同一標本の失敗後に遅れて届く成功を拒否する（同一ticketの再計算は許可しない）。通常の新標本はgapや最悪温度品質を解除しない。検証済み重力anchorはtiltのみ、独立headingを含むfull anchorは両軸と温度来歴を再初期化。strict時のstale/missingは両軸棄却。generation飽和はfail closed設計（飽和への実到達試験なし）。

初期化にfull evidenceを要求する保守的な独立候補であり、tilt-only起動は未対応。rebase成功時にgateを開くが、実producer/ingress/replay/公開は同一ownerで同期させる必要がある。advance直後からpublishまでは無効となり、高周期consumerの可用率を低下させ得る。外部payloadをticketに正しく結び付けること、真のgapを必ず通知すること、anchorの証拠を検証することは呼び出し側の責務。既取得copyの取消・TOCTOU・誤証拠・絶対Yaw/位置精度は保証しない。失敗後の新しい正常標本は局所失敗だけなら復帰するが、運動gapは明示anchorまで残る。

## ホスト回帰
include/clone_thermal_quality_latch.hpp と tests/clone_thermal_quality_latch_host.cpp。Debian g++ 14.2.0-19で C++11 -O2 -Wall -Wextra -Werror、および -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie を実行、双方PASS。
- 3456組合せ、98720 assertions、165の誤公開対象1080件全てで両軸正常公開なし、tilt-only 72、gap後full復旧108を再現。
- 新旧標本、古い世代、duplicate success/failure、非単調時間、期限0/未来/超過、epoch/revision/timeのuint64上限を検査。generation上限の到達、同時スレッド、実値payloadは未検証。
- 新規PC試験blob: header eb82aa44f6166447d717c36f3294b94d1c385502、test d4b80bdd1c802386691de8c87a5c9bba03c1940e。
再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_thermal_quality_latch_host.cpp -o /tmp/latch166 && /tmp/latch166
集計は合成網羅で実機故障率ではない。

## 資源
PC sizeof latch 40B、ticket 32B（既存時刻等の再利用前の独立型）。追加画像0B、動的確保なし、各操作O(1)。仮定200 cycles×400Hz/(2×240MHz)=0.0167%の全CPU相当（同期/実step/OS/driver/コピー除外）。実ESP32 ABI、cycles、可用率、精度は未測定。既存ThermalQualityとの型変換と実mailbox接続は未実施。165の16B追加は既存値再利用時の概算であり今回の40Bとは条件が異なる。

## 原典・次
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （2026-12-28確認、BMI270/240MHz dual core）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/98541099c5cb0c7670f2c12d8ba5e9a7cb3a7e9b/include/clone_live_snapshot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/98541099c5cb0c7670f2c12d8ba5e9a7cb3a7e9b/include/clone_thermal_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/98541099c5cb0c7670f2c12d8ba5e9a7cb3a7e9b/include/clone_thermal_owner_rebase.hpp
次: 161 C++回帰、実ThermalQuality/owner/payloadとlatch接続、同一排他境界での利用/無効化、advance-publish間の可用率評価、センサFIFO連続性証明、RTOS stop ACK/timeout/park、CI/ESP32 build。今回実機未接続。
