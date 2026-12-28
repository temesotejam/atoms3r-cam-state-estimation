# 180: owner寿命nonce・時計domain・旧producer隔離

2026-12-29 JST。開始main 91882b9ee597e64e7adf5c3ac1cd65dbfbf9a430。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、095/163/179、実quality latch/retained latch/slot/adapter/snapshot/thermal ingress/stop FIFOを確認。既存実装・本番・CI・基本方針は無変更。

## 問いと実コード監査
同じメモリ位置に推定器を再構築すると、PoseQualityTicketのepoch/revision/generation/sampleUsが再び一致し得る。実latchは初期化でgeneration=1、slotはnoncopyableだが生存期間を識別するfieldなし。#176/178のbuilderは同期単一owner専用であり、非同期completionが現に存在するという主張ではない。今後のqueue/外部consumer接続で、旧コピー・旧要求を持ち越す場合の契約が必要。実thermal ingressはepoch/seq/stamp、stop ACKはepoch/nonce/finalAttemptSeq/finalAttemptStamp、stop fenceのnonceは各instance内単調。これらだけでは再構築後の同一値衝突を排除できない。
ESP Timerはdeep sleep復帰でゼロから再開し、通常のlight sleepでは経過時間が反映される（公式資料）。時刻はboot domainをまたぐ一意識別子ではない。

## 提案（設計、未実装）
1. 同一boot内は推定器より長寿命のsupervisorが非zero uint64_t ownerLifetimeを単調発行。wrapで停止、破棄済みIDを再利用しない。通常advance/校正rebaseは既存ticketで管理し、別のowner構築でのみ新ID。producer/worker/consumerへ配布したIDは発行時に固定し、受信側で再stampしない。単一owner直列実行を維持。
2. producer record、worker completion、停止ACK、gap/fault通知、外部へ渡すpose/prediction copyの境界で寿命IDを照合してから既存のepoch/seq/nonce/ticket/age/品質検査を行う。旧IDの通知で新ownerをgapにしない。新IDによる誤再stampは防げないため、生成元の寿命に結び付いたhandleを使う。
3. 全volatile channelをbootで確実に破棄・再確立できるならboot IDを各packetに追加する必要なし。永続化・ネットワーク・外部機器の持ち越しを許す場合はboot/session domainも必要。独立したdomainを安全に生成・合意する方式は未決定で、再起動で0に戻るカウンタや時刻だけで代用しない。旧boot timestampは比較以前に棄却する。
4. 寿命IDはメモリ安全性を証明しない。close→新規発行停止→producer parkとmatching worker ACK→FIFO drain→全lease/飛行中callback退役の証明が揃うまで再構築・資源解放を禁止。順序や同期は既存095/117–126/163–164を踏襲。timeoutは停止維持・隔離でありACKではない。ACKや通知の照合も同じ寿命で実施。read copyは発行時の値にすぎず、利用直前検査と外部actuator commitの原子性は別問題。新しいheaderやwire ABIは今回変更しない。

## 合成モデル（実行済み、V8）
tests/clone_thermal_owner_lifetime_model.js は810 envelope条件（3 lifetime scenario×5 message kind×3 epoch×3 sample×2 localMatch×3方式）および128停止条件（6前提の全64組合せ×timeout有無）。2622 assertions PASS。localMatchは各channelでの既存検査全体を真偽に抽象化し、実C++や実RTOSではない。すべてのcaseは決定論的な契約の真理値表であり、並行インターリーブや物理IMUの証明ではない。

| 寿命境界（各方式45件のlocalMatch=true） | 既存fieldのみ誤受理 | boot内owner ID | boot＋owner ID |
|---|---:|---:|---:|
| 同一boot内再構築 |45|0|0|
| 別boot（owner ID再利用）|45|45|0|

各scenario/方式の正規envelope45件は全受理、localMatch=falseは全拒否。sameLifetimeは比較対照で、旧世代扱いしない。旧payloadのIDを現在値へ付け替える反例はどの方式も45/45受理（各scenario/方式）。domainは異なると仮定した。モデルでは単一のIDを照合する方式だけでは停止128条件中126条件で退役前再構築を許すが、6前提の論理積では0、全前提成立2条件のみ許可。timeoutの有無は退役証明そのものを変えない。これは実停止プロトコルの検証ではない。uint64_t寿命IDの最大値到達後に新規発行しない境界も確認。
実行コードの書込後取得blob 1afe4a6d30ef21bef76425b90c390edebce3ac94、commit 460324f5769e1c85d2a836dd1763645fa51fb26f、内容一致確認済み。

## 資源・精度（理論試算）
boot内ID 8B/record、16件FIFOなら+128B（64B→72Bと仮定）、snapshot 96→104B、予測72→80B、ACK32→40B。boot domainも64bit追加するならrecord+16B、16件+256B。ABI/padding/queue control/同期費用は未測定。supervisor counter 8B（lock/flag別）。画像バッファ0B、追加浮動小数演算0、各検査O(1)。400Hz ingress+400Hz publish+1kHz reader=1800検査/s、1検査100 cyclesと仮定し、240MHz×2合計の0.0375%、片core0.075%。コピー転送増は各8Bなら合計14.4 kB/sを一例とする（queueの二重copy等は含まない）。実測ではない。同期区間内で長いreplayを行わない。姿勢角精度改善ではなく無効な姿勢の誤採用防止。退役待ちにより停止時間は増え得る。停止中の姿勢連続性は別途証明し、未証明ならgap/再初期化。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html （2026-12-29確認、deep/light sleepの時計挙動）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （SMPのspinlock/critical section、対象SDKビルド未実施）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/91882b9ee597e64e7adf5c3ac1cd65dbfbf9a430/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/91882b9ee597e64e7adf5c3ac1cd65dbfbf9a430/include/clone_thermal_stop_fifo.hpp
外部コード転載なし、上流コミット未固定。

## 次
固定容量C++のowner lifetime envelope/allocatorを独立候補として追加し、実record/ACK/snapshot/旧ID通知のpreflightへ接続する回帰を優先。retag防止・同期退役・boot跨ぎdomain・既存161回帰・168 coalescing・実nominal kernel・CI/ESP32-S3 build/実機は未検証。実機未接続。
