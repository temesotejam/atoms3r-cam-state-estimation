# 174: 完了姿勢の保持認可と計算失敗barrierのC++候補

2026-12-28 JST。開始main 40e2f7b1dee9cd76713e1647c626c0639f2bab9c。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、167/168/173、実latch/pose snapshotと173試験を確認。基本方針・本番・既存exact latch・CIは変更しない。

## 問い
167の正常advance中の保持を実latchに接続する際、最新ticketの計算失敗後に新標本が来ると既存latchはpublished/consumedをresetする。epoch/revision/generationが変化しないため、旧snapshotの世代と鮮度だけを照合する実装では、失敗後にも古い値を認可できる。古い結果を最新に再刻印しないことに加え、失敗barrierを保持する必要がある。

## 実装候補
CloneThermalRetainedLatchは既存latchを内包、変更APIを経由させ、exact()はconst参照のみ。最後に消費された正常full-axis strict ticketのsampleUsを8Bで保存し、別のreadで照合。通常advanceでは保持し、現在ticketの失敗結果では0にする。その後のadvanceでは復活しない。新規の正常full-axis publishで置換し、それ以前のcopyを認可しない。strict累積温度悪化、gap/close/rebase/anchorで保持消去。barrier APIの拒否時も安全側で保持消去（generation枯渇時に既存latchがfalseを返しながら閉じる場合を考慮）。拒否された旧/duplicate結果は新faultとは区別して保持を変更しない。実際の欠測発見は別のgap通知を要する。nowが最新sampleより古い場合、maxAge=0、epoch/revision/generation違い、保持sample違いを拒否。tilt-onlyはexact APIでは利用可能でも保持fullには不許可。単一owner内、単一lifetime・単調時刻を前提とする。新owner再生成時の外部copy隔離は別途必要。

今回は認可層のみ。payload所有権、端点温度の利用時鮮度、予測誤差予算、実nominal計算と不可分のpublish、cross-core同期は未実装。173のthermalPoseSnapshotCurrentはexact-ticket経路のまま。168の遅延完了採用も未実装でD>=Tの飢餓は解消しない。コピーの撤回や制御commitまでの原子性を保証しない。保守的なbarrier拒否時消去は可用率を下げ得る。

## ホスト実測（合成）
既存include/clone_thermal_quality_latch.hppを取得内容から復元しgit hash-objectで eb82aa44f6166447d717c36f3294b94d1c385502 と一致確認。新header 13e0da49280e6080f0675e53907b6dcaefe0af26、test fd04bc0f031a7d639eefd9d019b884a22f7b6f71、両方mainから再取得してblobと内容一致。
```
g++ -std=c++11 -O2 -Wall -Wextra -pedantic -Iinclude tests/clone_thermal_retained_latch_host.cpp -o /tmp/ret174 && /tmp/ret174
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/clone_thermal_retained_latch_host.cpp -o /tmp/ret174san && /tmp/ret174san
```
両実行: cases=3360 accepted=98 naiveResurrections=5 base=40 retained=48、assert全通過。14イベント（通常pending、失敗、失敗後advance、新成功、旧結果、gap、close、rebase、full anchor、strict stale、gap後tilt、失敗後新成功、duplicate、拒否anchor）×6 ticket変種×10利用時刻×4 age。独立event表で期待値照合。失敗後advanceで単純な世代+鮮度判定なら再認可する5条件を全拒否。98/3360は故意に異常・期限違反を多くした試験の採用数であり実利用率ではない。人工時刻100us間隔は境界試験用、推奨周期ではない。generation枯渇の実到達、長いランダムevent列、欠測通知遅延、並行実行は未試験。

## 資源・精度
PC sizeof既存40B、候補48B（+8B）、payload別。既存96B snapshotを後で1個所有すれば48+96=144Bの概算（alignment/lock/一時領域別）。認可O(1)、行列・三角関数・画像buffer・動的確保なし。仮に追加readと更新を各100 cycles、400Hz advance+400Hz publish+1kHz readなら180000 cycles/s、240MHz片core0.075%、2core全体0.0375%。仮定であり実ESP32 cycle/lock/コピー/外挿/既存積分は含まない。姿勢精度の追加実測なし。保持ageに対して100deg/s・4msなら0.4degの時間差相当（一定角速度、推定誤差別、外挿なし）。173の予測を用いる場合でも温度ageとB/A誤差予算を別途検査する。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-28確認、240MHz dual core）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （SMPでは片core割込禁止のみで相互排他不可、spinlock等が必要）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/40e2f7b1dee9cd76713e1647c626c0639f2bab9c/include/clone_thermal_quality_latch.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/40e2f7b1dee9cd76713e1647c626c0639f2bab9c/include/clone_thermal_pose_snapshot.hpp

次: 保持認可と96B不変payloadの不可分publish、173の利用時温度/gyro期限と外挿、同一ticket異payload拒否、失敗後copy/owner再生成、161残存C++回帰、RTOS同期とcycle測定。実機未接続、ESP32 build/CI未実施。
