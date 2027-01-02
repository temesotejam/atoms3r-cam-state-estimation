# 289 満杯入力queueと独立gap/取消の公開フェンス
2027-01-02 JST / V8有限インターリーブモデル / 採用保留

## 問い
main a855f1ac2e2726b18882aa5307718e0de6ef1239 の方針4ファイル・進捗索引・#288・include/boot_replay_owner.hpp・include/boot_timed_mailbox.hppを確認。#134/#162-165/#184での独立入口・旧owner隔離、#282の未報告入口欠測、#286のrevision契約を踏まえ、#288の満杯queueで最後のイベントが欠落して後続イベントがない場合にも、初期化候補の公開を拒否できるか。特にprecheckとcommitの間に届くgap/取消を対象とする。既存ownerのgap()は直列呼出を前提とし、内部候補を解放するがliveを変更しない。既存mailboxは推定器のcommit・permit消費を所有しない。

## 再現方法
node tests/boot_gap_cancel_fence.js
候補(epoch=1,key=7,generation=0)準備済み。P事前判定→C公開の順序を固定し、D制御queue排出、G欠測検出、X取消、R resetとの全順列360通り。容量1/2/4、初期fill 0..容量、G世代0/1、X key6/7、R無効/有効の計80条件を掛ける。Gは検出済み欠測のみ、Xは元epochの取消、Rはepoch2へ移行。同一の候補1件のみ。モデルAは満杯時に制御通知も破棄する同一queue、Bは独立gap世代/取消フラグをP時だけ読む、Cは独立情報をcommit境界でも照合。全方式でepochをcommit時に検査。Dは一回のみ、通常データ処理や時計/期限は含まない。独立oracleは順列の位置関係から、C前に現行gap/該当取消/resetがあったかで判定。現実の確率でない。

## V8合成結果
|方式|正当公開|誤公開|誤拒否|
|---|---:|---:|---:|
|A 同一queue制御|9360|7208|0|
|B 独立制御/Pのみ|9360|4560|0|
|C 独立制御/commit再照合|9360|0|0|

28800条件、28832検査PASS（ACK下記32条件込み）。満杯・現行GがCとDより前・resetなし・旧key取消という末尾欠落代理450条件では誤公開A/B/C=450/180/0。独立gap情報をPだけで読む方式でも検査後競合が残る。
ACKの抽象モデルはg=1..8を読み、新規gap 0..3回後にackする32条件。無条件clearは新規gapを24/24条件で消去、世代一致時だけackする方式は0。これはcompare-and-ack述語の有限確認であり、実atomic操作の検証ではない。

## 設計候補
producerはqueue投入失敗/検出したFIFO異常を同一data queueに再投入せず、現行epochに束縛した単調gap generationに記録する。取消は現行epoch+grant keyに束縛。resetは古いproducerの通知を拒否。ownerは準備時にgenerationを記録し、公開時に共有ロック内でepoch/generation/key/取消/既存revision/期限を再検査し、内部と公開状態を一体commitする。重い再伝播はロック外。gap/cancel側も同じ線形化契約を守る。通知は起床用であり真実の記録ではない。ACKで後から発生したgapを消さない。generation上限ではfail closed、新epochへ明示遷移。新規候補はgap境界後の有効な観測だけから作る。旧キュー内データの隔離・排出と公開済み姿勢の品質失効は別途設計（#165/#184参照）。C後に検出した欠測を遡及的に防止はできない。

## 原典・実センサ上の注意
- Bosch Sensortec BMI270 Datasheet BST-BMI270-DS000-08 rev1.6 (2026-03), pp36,38: https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.PDF
  header modeのskip frameは次のread burst冒頭、欠落数は255で飽和。stop-on-fullでは実際の欠落位置を示さない。read中に追いつかず新データが失われる場合はERR_REG.fifo_err。sensortime frameはFIFOを読み空にした場合に付く。欠落した論理イベントの種類/時刻をskip数だけで確定しない。未検出物理欠測は本方式でも保証できない。
- Bosch SensorAPI https://github.com/boschsensortec/BMI270_SensorAPI/blob/master/bmi270_examples/aux_fifo_watermark_header_mode/aux_fifo_watermark_header_mode.c : skipped_frame_countとsensor_timeの取得例（master可変、commit未固定、移植未実施）。
- ESP-IDF v4.4.5 SMP critical sections https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html : 割込み禁止のみでは別coreを排他できない。実ロック内でblocking queue操作を行わない。
- M5Stack仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM

## 資源・精度
gap generation/ACK generation/取消keyを各uint64_tとする追加field 24B、取消有効bit等を含めた32B程度の設計概算（既存epoch/key共有、lock/alignment等は別）。追加画像buffer 0B。O(1)比較。240MHz×2、仮に公開200Hz＋読取1000Hzの全1200処理に追加250–1000 cyclesなら0.0625–0.25%の2core時間。gap/取消の更新・競合待ち・driver負荷は別計測。これらは仮定であり実測でない。角度精度は未評価。欠測時に不適切な候補を公開しないことと物理的真値への精度は別。

## 次
独立gap/取消フェンスをC++11で実装し、旧epoch/key・generation上限・ACK競合・実owner prepare/commit・通常公開品質との一体化を回帰。実FIFO ODR/時刻・ERR_REGの読出し/欠測検出遅延、WCET測定。V8合成モデルのみ、CI/target/実並行/実機未検証。基本方針・本番動作は変更しない。
