# 225 窓横断の試行台帳と適用ACK C++11候補
2026-12-30 JST / 開始main 0bf1c830fdae7d62a30247a94b731bf45420ba30

## 問い・一次資料
#224の低FPS再試行を#223から独立した固定容量の台帳として実装できるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引の最新部分、#223実headerとpool試験、#224報告とモデルを確認。#224最終commitのpush workflow一覧は空（CI結果不明）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/0bf1c830fdae7d62a30247a94b731bf45420ba30/include/pose_visual_window_request.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/0bf1c830fdae7d62a30247a94b731bf45420ba30/research/224_pose_visual_low_fps_retry.md
- https://docs.m5stack.com/en/core/AtomS3R-CAM — 240MHz×2、GC0308公称最大30fps、実効FPS未確認。外部コードの取り込みなし。

## 契約
単一の直列化されたscheduler/姿勢ownerが台帳を操作し、workerからの完了通知はowner経由とする。追加ロックを内部に持たない。固定epoch・単調時計・同一owner寿命を前提とする。画像seqとstamp、window、channel、開始回数を照合する。各frameの各channelは開始時に回数を予約し、窓をまたいで最大2開始。hard vetoと予算不足は開始を認めない。窓内の期限・age設定の変更を拒否し、差分比較で加算overflowを避ける。古ticket/重複finish/active中close/ACK待ちcloseを拒否する。決定的品質不足または適用成否不明は同frameの再試行を禁止。適用確定ACKだけでseqとcapture stampのwatermarkを更新し、明示的な未適用なら残予算内で再試行可能。新しいframeへの移行後は旧seqを拒否する。成功側の結果は窓内だけ保持し、窓横断では再計算する。新しいframeへの切替はclose後のみ。
重要: beginApplyは実際の姿勢更新ではなく予約にすぎない。呼出側でhard認可/現在時刻/実適用を同じ直列化境界に置く必要がある。ACKは実際の効果を表す契約であり、台帳のみで保証しない。未返却ACKはpendingのまま停止するため、timeoutでunknownを確定するowner側の処理が必要。unknownの隔離は当該frameのみであり、推定状態の整合性は別途評価する。#223と独立、実pool/停止/retarget/worker通知経路/時計取得との統合未実装。異なるownerやepochのticketを混ぜない。窓を開き直した際にage上限を変更できるため、実装接続時は一貫した設定を外部で保証すること。

## ホスト実行
Debian g++ 14.2.0、C++11、-O2 -Wall -Wextra -Werror および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie の双方で実行。216条件（3×3 worker outcome、3 ACK、2 permit、2 late、2 same/new frame）、適用確定2・曖昧2。期待式との一致、旧/重複ticket拒否、未確定ACKとactive中のclose拒否、窓横断cap、期限等号・予算等号・hard veto・時刻逆行・期限設定すり替えの追加assert PASS。合成試験の件数であり実際の発生率や姿勢精度ではない。試験は直列であり自由競合未検証。
- sizeof(x86-64実測): ledger 64B、ticket 24B。#224の40B概算に窓ID・期限束縛等が加わる。既存ownerとの重複削減余地あり。追加画像0B、固定2channelの管理O(1)。
- 純CPU時間6ms/channelの仮定では4fps正常時2channel×4×6ms=48ms/s（2core全体2.4%）、全frameで2ペア処理する上限96ms/s（4.8%）。10Hzの窓では単純な4開始/窓の上限240ms/s（12%）だが実行予算/鮮度でさらに制限する。管理CPU時間は未測定。実機推定精度も未測定。
- ホスト実行したblob: header b38dedc4433e21c6c2ad239c511c3fdf068b97b1、test 67d9ef9baacd471b441f7e032553af014b2a89db。GitHub取得blob一致。#224 JSと#225 hostを既存CIに登録（新CI未確認）。

## 次
#225の実pool・#223要求管理への接続（独立台帳の二重計数回避）、単一姿勢ownerで実効果とACKを線形化・timeout/unknown時の状態回復、#216予約/#217carry/#207 telemetryの統合。成功側結果の窓横断保存は追加の寿命契約が必要で今回は行わない。実RTOS/target ABI/実機CPU・RAM・精度未検証。基本方針・本番firmwareは変更しない。
