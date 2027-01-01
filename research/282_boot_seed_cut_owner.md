# 282 初期化seedとイベント境界の一体化・独立owner watermark
2027-01-02 JST / V8合成契約試験 / 採用保留

## 問い・現行コード監査
README/AGENTS/PROJECT_POLICY/TINY_NN、mainの索引末尾と#281、boot_event_ring.hpp (blob 5411bdc0981164c0e361c2fb8e42bce176032e57)、boot_permit.hpp (3bb6c0099dd4babd0696d27f635ce1d8e0d220f5)、async_imu.hpp (fcfe9b533db9d7fbc9d77a13a8fe2d115720353d)、rest_window.hpp (6b3fb753d8831446872c053afe5747c9cdb7e0f6)、boot_deadline.hppを確認。
BootPermit::feedはready時にq/bias/gyroを保持するが履歴cursorは持たない。BootEventRing::replayは範囲と独立endを検査するがseedとstartの対応は呼出側契約。初期化がgyro+accel同一batchで成立する場合、seedは集約重力とbias、最後のgyroから生成される。batch全体を初期化に消費したと明記し、その直後のcursorを同じowner処理内で確定する候補とする。後続の同時刻別イベントは再生対象。旧liveと初期化seedの姿勢一致を要求しない。

## 契約候補
- ownerは取得済み各gyro/accelイベントに連番を割り当て、履歴push成否とは独立にnextを進める。連番overflowは停止。取得と推定の順序を固定し、seed生成に使ったbatchの全イベント処理後にBootKeyとBootCursorを同時に封印する。任意の外部callerによるseed/cursor組み替えを禁止。
- 履歴末尾をowner nextの代用品にしない。push失敗または入口の明示gapで候補を無効化する。既存のliveの継続可否は別契約。epochは再利用しない。
- 公開直前にkey、epoch、独立end、期限、現在のlive watermarkを再検査する。同じowner内でのみ実施。並行readerのsnapshotは別の同期設計が必要。
- Bosch BMI270 datasheet rev1.6 (2026-03) §4.7.2 p38: header modeのskip frameは次のreadout先頭に出る。stop-on-full時は実際の欠落位置と異なる。読み出し中にも新frameが失われ得てERR_REG.fifo_errに記録される。従って報告された欠落位置を推測して部分再生せず、影響する候補を保守的に破棄。FIFO未利用のポーリング方式では欠測を全検出できると仮定しない。実装時はドライバのエラー読出・クリア条件を別途監査する。

## 実行済み試験
tests/boot_seed_cut_owner_contract.js をV8で実行。Nodeでも再現可能: node tests/boot_seed_cut_owner_contract.js
容量4/8/16/32、後続0..36イベント、同時刻有無、正常/中間履歴欠落/末尾履歴欠落/入口gap報告あり/入口gap報告なし、正常/誤key/誤cutを組み合わせた4320条件。無意味な空列欠落等は除外。
- 観測可能な契約oracleとstrict判定の不一致0、許可256（健全128と未報告入口欠測128）。
- 健全128条件のうち、時刻だけで > seed.t を選ぶと60条件でイベント列不一致。
- 正しいtokenの末尾履歴欠落条件で、独立endの代わりにring cursorを用いると128条件を誤許可。
- 正常取得条件でseedのkey/cutを別引数として無検証に受け付けると256条件を誤許可。
- 未報告の入口欠測を128条件で許可: 連番はセンサ物理サンプルの完全性を証明しない。
上記は別々の対照条件で、件数は合計しない。数値姿勢・時間・並行処理の実測ではない。JSモデルは整数の小範囲のみで64bit境界・時計期限を再試験していない。seedの識別値を変更できないowner APIが必要であり、比較述語だけで任意callerによる偽造を防ぐものではない。

## 資源・精度
既存#281のPC ring32=1072B、AsyncTilt=104B。追加案はpending開始cursor 16Bと独立owner next/epoch 16B、gap flag 1B、合計33Bのフィールド（64bit整列を仮定し別構造体なら40B程度、既存epoch共有で削減余地、sizeof未測定）。新規画像0B。O(1)/event、再生O(k)は既存と同じ。1kHz gyro+400Hz accelのホストevent仮定、追加50cycle/eventなら240MHz片core 0.0292%、2core合計0.0146%。実ODR・FIFO burst・割込み・I2C/排他・WCETを含まない仮定。精度は評価せず、イベント完全性が姿勢真値を保証するとはしない。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/9f55c2e66805cb1c20a8ed05004929f6d43e882a/include/boot_event_ring.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/9f55c2e66805cb1c20a8ed05004929f6d43e882a/include/boot_permit.hpp
- https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.PDF (BST-BMI270-DS000-08, §4.7.2, p38)
- https://docs.m5stack.com/en/core/AtomS3R-CAM
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html
外部コード転用なし。Git直接接続DNS失敗、GitHub APIで更新。

## 次回
C++11 owner専用seed/cursor一体型候補、batch原子性、独立末尾と明示gap、既存AsyncTilt/BootPermitとの実接続と期限再検査、64bit/epoch/取消/旧回帰、同期snapshot、初期P、3D/1kHzと共有カメラ。CI/ESP32/実機未検証。基本方針・本番コードは変更なし。
