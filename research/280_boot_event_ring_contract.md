# 280 BootPermit再伝播の固定長イベント境界・欠落検出モデル
2027-01-02 JST / V8合成契約試験 / 採用保留

## 問い
#279で全イベントを保存すべきことが分かった。固定長リングから初期化候補の後続イベントを抜き出すとき、上書き・等時刻・欠落・epoch変更を区別できるか。開始main b7686ec02d19f4a2a8261ce88901a9b2bd3990cb。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#279、AsyncTilt/Tilt/BootPermitを確認。#104/#135のgyro履歴と入口queue、#208/#209の窓closeとは異なり、今回は非同期gyro/accel両方のready直後の境界に限定する。

AsyncTiltは同じ時刻のgyroとaccelを別入力として扱う。時刻だけで開始境界を示すと、ready時刻に後続accelが残る場合に取りこぼすか、すでにseedへ反映した入力を再適用する。seedの準備が完了したowner処理順の次イベント連番を保存する。ownerの独立した処理済みwatermarkを終了境界とし、リングのnextと一致することを検査する。リング自身の末尾を終了根拠とすると末尾欠落を検出できない。

## 契約候補
- 単一owner、共通host時刻、非減少時刻、同時刻は受け付けた順序の連番を保持。補正の戻り値に依存せず入力を保存。
- cursorはepochとnext（次のイベント番号）。半開区間[start,next)。startが最古保持境界より古い、endがowner watermarkと不一致、epoch不一致、連番穴、時刻逆行の場合は拒否。空区間も検査対象。
- 現epoch内で連番穴・重複・時刻逆行・uint64次番号のoverflowは履歴をpoisonし、以降は新しい明示epochを開始するまで拒否。旧epochイベントは現epochをpoisonしない。校正変更も新domainにする設計候補。リング再初期化のepoch単調管理は上位ownerの責務。
- 実センサの欠落は、連番を欠落より前の入口で生成するか別のgap通知がない限り検出不能。独立watermark自体が間違う場合も保証しない。再生前の検査・候補への適用・再検査・公開は別途C++で統合する。

## 合成試験
tests/boot_event_ring_contract.js をV8で実行。容量1/2/4/8/16/32/64、開始連番0/100/uint64上限近傍、0〜2N+2件、全開始cursor、終了watermark -1/0/+1、等時刻2イベント、旧epoch、重複/欠落/時刻逆行/overflowを検査。期待値は線形配列の保持範囲とcursorで独立判定。
- 109152区間照会、許可26352、拒否82800、804365 assert PASS。
- 許可区間のうち、開始境界の直前直後が同時刻であるもの12669件。これらは時刻だけで境界を一意に表せない例数（実環境での割合ではない）。
- 末尾欠落、旧epoch、重複、穴、逆行、overflowの明示境界試験PASS。実AsyncTiltへの姿勢再生は今回未実施。これはV8モデルの構造検査でありC++/RTOS実装の検証ではない。

再現: node tests/boot_event_ring_contract.js （このrunではV8でrun()を実行、Node CLIは未実行）。

## 資源試算
#279の24B/eventを利用。連続番号は物理slotから導出できるため、単一owner・連続prefix保証下なら各eventへの8B seq付加を省ける候補。ただし実モデルはseqを保存し照合しており、省略版は未検証。32slotでevent 768B、seqも保存するなら1024B（ABI/配置未確認）。epoch/next/last各8B、size/flags等を含むmetadata概算32B、cursor 16B/個。計800Bまたは1056B＋cursor。画像追加0B。append O(1)、preflight/replay O(k)、32slot上限。実装ではout配列を別確保せずowner上でpreflight後に候補へ逐次適用する案。モデルのJS配列・BigIntの実メモリはこの値に含まれず、C++ sizeofではない。

固定周期1kHz+400Hzでは20msの最大28入力（#279の条件）。32slotは4件余裕、平均1400/sで約22.86ms分。FIFO burst・owner backlogがある場合は保証不能。32イベント×500〜2000cycleを仮定すると240MHz片coreで66.7〜266.7us。毎秒10回の最大再生なら2core合計0.033〜0.133%。ログappendを100cycle/回と仮定すると1400/sで0.0292%。未測定。実行時間、排他、キャッシュ、割込み、姿勢真値誤差は未検証。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b7686ec02d19f4a2a8261ce88901a9b2bd3990cb/include/async_imu.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b7686ec02d19f4a2a8261ce88901a9b2bd3990cb/include/tilt.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b7686ec02d19f4a2a8261ce88901a9b2bd3990cb/include/boot_permit.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b7686ec02d19f4a2a8261ce88901a9b2bd3990cb/research/279_boot_replay_event_contract.md
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)
- https://docs.px4.io/v1.15/en/advanced_config/tuning_the_ecl_ekf (遅延融合の設計例、#279で参照)
外部コードの転用なし。外部資料コミット未固定。

## 次回
固定長C++11実装・実AsyncTilt再生、入口欠落とowner watermarkの結合、BootPermitの取消/期限再検査、状態品質・連続区間の公開、3D/1kHzとカメラ特徴共有。基本方針・既存コード・本番ファームウェアは変更しない。CI/ESP32ビルド/実機未検証。
