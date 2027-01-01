# 283 BootPermitと固定長IMU再伝播のowner限定C++11統合
2027-01-02 JST / ホスト合成試験 / 採用保留

## 問い・基準
main fc10d6cd7bec3fe9f425a50710cb59e24c4ab7eb のREADME/AGENTS/PROJECT_POLICY/TINY_NN、研究索引末尾、#282、BootPermit、BootEventRing、AsyncTilt、RestWindow、BootDeadline、Tiltを確認。#282で検証したseed/cutの一体化を実際の既存C++で実現できるかを調べる。旧実装を変更せず独立アダプタを追加。

## 候補
BootReplayOwner<N>は単一owner専用・コピー禁止・一意epochにつき一寿命。全取得batchのgyro/accelを順に独立連番へ反映。BootPermitがreadyになったbatch全体をseedに消費し、private seed/cut/keyを封印。既存applyをprivate seedにだけ適用し、外部公開期限・取消はアダプタが保持する。リングはseed確定時にplacement newで同じ領域に構築（ヒープ確保なし、未初期化slotをコピーしない）。pending以外では履歴保存しない。push失敗・入口gap・時刻逆行・連番overflowはtransaction解放。次回の許可で新しいseedを生成できる。
publishは独立owner nextを終端として既存ring.replayを実行し、候補状態の時刻と外部ownerが保持する同一連続区間のwatermarkを比較。開始と公開直前の時計で元の許可期限/3s/ready+20msを検査し、正常時のみliveとprovenanceを代入。matching完了は成功/失敗とも消費。古いkeyでは消費しない。時計callback・読者・取消・reset・入口gapは同じownerで直列、非再入。watermarkの正しさ、時計の大域単調性、tail実行時間上限は呼出側の責任。

## 実行済みホスト試験
Linux g++ Debian 14.2.0、既存6ヘッダーを取得・ローカルgit hash-objectでGitHub blobと完全一致確認。新規ヘッダーblob 55632daf9fb7e834a9a453763d099488033ae8a2、試験blob f44ef8d6cc50d3f3b6d108f05a793c41175e5b35。
再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_replay_owner_host.cpp -o /tmp/owner && /tmp/owner
sanitizer: g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/boot_replay_owner_host.cpp -o /tmp/owner_san && /tmp/owner_san
容量4/8/16/32、後続0..36イベント、等時刻有無、正常/入口gap/取消/expire/入口期限切れ/時計逆行/watermark超過の組み合わせ計2072条件、双方PASS。
- 許可128件: 同じBootPermit seedからの逐次AsyncTiltとq全成分、stateUs、gyroUs、補正回数一致。
- 拒否1944件: 既存姿勢・状態時刻・provenance保持。
- 全条件で古いkey拒否、新規許可再開始、旧期限通知拒否。追加のUINT64_MAX直前連番試験PASS。
- 正常128件は同一初期状態からの再現性であり、物理真値との誤差ではない。試験中のgapは明示通知のみ、未報告欠測は検出不能。リングpush失敗の直接注入・取得ドライバ・全旧回帰・並行処理・reset跨ぎ・tail上限超過は今回未検証。

## 資源
PC sizeof: owner32=1440B、owner64=2464B、既存ring32=1072B、Permit=176B、AsyncTilt=104B。owner32はring32+Permitより192B増（private seed含む）。replay中に候補2個（208B）とsnapshot等の一時領域があり、実stack peak未計測。追加画像0B、取得ごとO(1)、再生O(k)。1kHz gyro+400Hz accelの仮定で32slotは平均22.86ms。500〜2000cycle/eventを仮定すると240MHz片coreで32イベント再生66.7〜266.7us、毎秒10回なら片core0.0667〜0.2667%、2core合計0.0333〜0.1333%。通常の連番更新を50cycle/eventと仮定すれば全体0.0146%。コピー、時計、割込み、I2C、排他、WCETを含まず、実機測定値ではない。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fc10d6cd7bec3fe9f425a50710cb59e24c4ab7eb/research/282_boot_seed_cut_owner.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fc10d6cd7bec3fe9f425a50710cb59e24c4ab7eb/include/boot_permit.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fc10d6cd7bec3fe9f425a50710cb59e24c4ab7eb/include/boot_event_ring.hpp
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2027-01-02確認、240MHzデュアルコア、BMI270。実機revisionは未確認）
外部コード転用なし。Git直接接続はDNS失敗、GitHub APIで更新。

## 次回
外部watermarkをowner自身が保持する設計と同期snapshot、同一batchの観測境界・時刻/連番の異常注入、実FIFO入口gap生成と世代付き通知、期限tailのtarget測定、旧回帰/CI/ESP32ビルド。初期P、3D融合、1kHz、共有画像の統合を継続。基本方針・本番コードは変更なし。
