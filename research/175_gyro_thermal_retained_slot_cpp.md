# 175: 完了姿勢payloadの所有と保持認可の一体化候補

2026-12-28 JST。開始main 2d7a14733a05227b85715ae3dff36ac018d278b0。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、174報告、実173/174 headerと試験、history/live/extrapolation/tiltを確認。基本方針・既存候補・本番・CIは変更しない。

## 問いと実装
173では外部から渡されたsnapshotをticketで認可するため、同じticketの別payloadや読取後に書換えたcopyをticketだけでは識別できない。174は保持認可のみ。新しいCloneThermalRetainedSlot<Snapshot>は認可latchと私有snapshotを一体にし、単一serialized ownerのメソッドでpublishとslot更新を行う。readは外部snapshotを入力とせず、内部の値をcopyする。snapshot型は173の形状を前提とする。producerとconsumerがcopyを書換えてもslotに影響しない。同一ticketの2回目のpublishは拒否し、current ticketの失敗/不正数値は失効、異ticket payloadは拒否（別の真の欠測発見はgap通知が必要）。通常advanceは保持、full-axis strictのみ、gyro/温度の期限を別々に利用時に照合。拒否readはout不変。失効後のslot bytesは残るがread不可。ownerはcopy不可。

これは論理的な不可分操作の候補であり、実際のatomic/cross-core同期ではない。publish入力は信頼できるownerが173のbuilderで作る契約で、外部の任意payloadが正しい計算結果と証明されるわけではない。owner再生成時、readに外部copyを渡す経路はないが、同一ticketの古いproducer completionは識別不能なので寿命nonce/producer drainが必要。copy後の失効とactuator commitの競合も未解決。current ticket以外の完了は不採用なので168のcoalescing飢餓対策は未接続。173の実builder・170外挿との接続は次回。外挿はcopy後にlock外で行い、利用時の追加期限・誤差予算を別途適用する設計候補。

## ホスト検証（実C++、合成fixture）
ローカルgit接続不可（DNS）だったためGitHub connector取得から174/166 headerを再構成、git hash-objectで実blob 13e0da49280e6080f0675e53907b6dcaefe0af26 / eb82aa44f6166447d717c36f3294b94d1c385502 と一致。173と同じフィールド配置のfixtureで検証（実history/builder/nominal kernelは未使用）。新header blob 63763ea2a6d04d8e1b6e71f821ac44c92a676dd3、test blob 6ab5c15836b172da016161ea95905ec629b0cf44、mainから再取得してホスト試験のblobと一致。
```
g++ -std=c++11 -O2 -Wall -Wextra -pedantic -Iinclude tests/clone_thermal_retained_slot_host.cpp -o /tmp/slot175 && /tmp/slot175
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/clone_thermal_retained_slot_host.cpp -o /tmp/slot175san && /tmp/slot175san
```
両実行: cases=1296 accepted=216 duplicate=108 snapshot=96 slot=144、assert全通過。12イベント×gyro期限3×温度期限3×読取時刻12の独立期待値。旧/duplicate/異ticket/partial/失敗後advance/recovery/非有限rate/close-rebase/staleを検査。採用216では読取copyの書換え後の再readが元payloadを返した。同一ticket異payload duplicate 108/108拒否。gyro-onlyと温度-onlyの期限100us/101us境界、新ownerの空slot拒否を追加。100us刻みは境界試験で運用推奨値でない。216/1296は人工的異常試験の結果で実利用率ではない。長時間並行試験、実builder、温度観測時刻がgyroより古い条件、時刻単調性の外部保証、実精度は未検証。

## 資源と同期
ホストsizeof fixture96B、owner144B（48B latch+96B slot）、一時入力/出力とlockは別。動的確保なし、追加画像buffer 0B、publish/read O(1)。400Hz成功publishと1000Hz成功readなら論理copy量 96*(400+1000)=134400 B/s（物理RAM trafficやキャッシュは別）。仮に検査+copyを各300 cyclesとすれば420000 cycles/s、240MHz片core0.175%、2core全体0.0875%。仮定でありRTOS lock待ち、advance、replay、外挿、実測cycleを含まない。例えば100deg/s・5msの保持は0.5degの時間差相当（定速、元の推定誤差別）、今回の試験は精度改善の測定ではない。ESP-IDF SMPのcritical sectionはspinlock取得中も割込遅延を生じ得る。ロック内は検査と固定copyだけ、history replay/外挿/ログは外で実行する案。実際のクリティカル区間のp99/最大時間を測って採否判断。

## 一次資料
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （2026-12-28確認、240MHz dual core）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （SMP critical sectionと短時間化の制約）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2d7a14733a05227b85715ae3dff36ac018d278b0/include/clone_thermal_retained_latch.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2d7a14733a05227b85715ae3dff36ac018d278b0/include/clone_thermal_pose_snapshot.hpp

次: 実ThermalPoseSnapshot型＋builder＋外挿との回帰、owner寿命nonceと旧producer隔離、温度/gyro非同時刻境界、lock内copyと外の予測・利用時失効、161残存回帰、168coalescing、ESP32 cycle/CI/実機。実機未接続。
