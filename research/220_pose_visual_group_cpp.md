# 220 共通owner C++11 と同一frame結果の一回消費
2026-12-30 JST / 開始main 8654681129f17ccd8181109d8df9ae706e802693

## 問い・原典
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#218/219、実pose_visual_commit.hpp、locked_camera_pool.hpp、shared_camera_pool.hpp と試験を確認。#218最終commitのpush run照会は空でCI結果不明。#219の共通停止と消費再認可を固定容量C++11メタデータ候補にし、旧ticket、部分失敗、重複消費、異frame、世代変更を評価する。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8654681129f17ccd8181109d8df9ae706e802693/research/219_pose_visual_group_stop.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8654681129f17ccd8181109d8df9ae706e802693/include/pose_visual_commit.hpp (blob aba68537b8b7171bd4a28f899c007ac5192cf5b3)
- https://docs.m5stack.com/en/core/AtomS3R-CAM : 2x240MHz、最大30fps、公称値。
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html : us時計とdeep sleep時の原点変更。固定SDKの実命令列/遅延は未検証。外部コード転用なし。

## 設計
include/pose_visual_group.hpp: 2channel固定、共通lock/世代、owner付き単調ticket、channel毎active/latest、消費済みseq。beginで期限と予算、finishでticket同一性と世代/stop/期限/鮮度/seqを検査。finishは必ずlease解放後に呼ぶcaller契約で、今回はpool呼出しを内包しない。stopは終端、invalidateは世代更新（稼働中ticketは解放後のfinishまでbusy維持）、counter枯渇時stop。retiredは全active消失でありtask joinではない。同一owner/世代/seq/stampの両結果をsnapshotし、consumeで現在の結果・両処理の期限・消費期限・鮮度を再検査して一回のみ値を確定する。部分失敗では新しい結果を公開しないが、以前の未消費pairは期限/鮮度内なら利用可能（最新要求成功を保証しない）。値は診断用uint32で、実際の姿勢更新や物理効果を同期していない。snapshot/consumeのageと消費期限はcallerが一貫した方針で指定する。オブジェクト破棄後のticket/コピー利用禁止、poolの単調sequenceと共通clock domainが前提。独立した任意画像処理は必須補正を待たせない。

## PCホスト検証
g++ Debian 14.2.0 x86-64, C++11, -O2 -Wall -Wextra -Werror -pthread および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -pthread で実行、両方PASS。
- 2 seq x 2 stamp x 2 成否 x 3 revoke x 10 now x 12 age = 2880合成条件。独立期待式に一致、49条件採用（各採用後の再消費は拒否）、他2831条件不採用。発生率/姿勢精度ではない。
- 別owner ticket、invalidate中busy、旧ticketによる新worker退役の拒否、古いsnapshotの新seq/新世代での消費拒否を確認。
- 実2 worker threadの停止先行200試行。両worker開始後stop、早期retired拒否、両finish棄却、終了後retired。自由競合/TSan/実pool producerは未試験。
- header blob 3ed4e5b37a232ec592efe2b7a558fc17305e4462 / test blob 08789a8cb010ac0e3660fc9afcb58a9ad0bbe6b1。PC git hash-objectとmain再取得一致。直接cloneはDNS失敗、GitHub APIで書込。今回CI登録なし。

## 資源と採用判断
PC sizeof group=248B (std::mutex込み)、Pair=104B、#218独立2gate 192Bより56B増 (29.2%)。機能差があり同等機能比較ではない。追加画像payload 0B、固定2channelでO(1)。2 begin+2 finish+snapshot+consumeの6 lock対/組、10Hzなら60対/s。仮定100〜500cycles/対、2x240MHz全体0.00125〜0.00625%（時計/待ち/演算/lease/実RTOS除外）。target RAM/CPU/stackではない。共通lock競合やpair待ちによる観測頻度低下は未測定。独立視覚補正の経路にこの一括待ちを入れない。

## 次
RAIIでrelease後finishを保証する実LockedCameraPool接続、別thread producer/2 reader、期限超過・exact miss・部分失敗と再取得、古いpairの扱いを明示する窓ID、消費確定と姿勢更新のowner境界、CI/target計測。#216予約/#217carry/#207 telemetry接続、実機CPU/精度は未検証。基本方針・本番firmware・既存baselineは変更なし。
