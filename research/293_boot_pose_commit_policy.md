# 293 実AsyncTiltのcommit時二重鮮度・残余期限・state/value整合性
2027-01-02 JST / C++11 PCホスト試験 / 採用保留

## 問い・設計
main 1e461585c0c236dab21160afc49be86a44b2997e のREADME、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引の最新部分、#292、boot_atomic_state、boot_pose_freshness、AsyncTilt、Tilt、boot_deadline、BootReplayOwnerを確認。#292のread側だけの検査では古いgyroを持つ内部stateのcommitを止めない。またlock待ちやclock取得後のコピー時間で期限を越え得る。BootAtomicStateにopt-inの静的CommitPolicyを追加し、既存の既定policyは従来通り。BootPoseAtomicState候補はlock内の同じ時計nowに対し stateAge/gyroAgeの両方とtail（時計サンプルから公開までの検証済み上限）を検査し、さらに実AsyncTilt::snapshotと公開valueのq・stateUs・gyroUs一致を検査する。epoch/mark/revision/key/gap/boot deadlineの既存検査を維持。加算オーバーフロー回避のため残余時間を差で比較し、UINT64_MAXを跨ぐtailも拒否。拒否時にstate/revisionを変更しない（boot permit消費は既存通り）。tail=0はその瞬間だけの検査。通常の既存呼出しは既定policyで動くが、厳密な関数型/ABI互換性は未検証。直接の旧policy使用や旧read APIを禁止する本番統合はまだ行わない。

## ホスト試験
Git直接接続DNS失敗、GitHub API原文をPCに転記し、既存5ヘッダーのgit blob hash一致を確認: boot_atomic_state aea644ab6a528ab8a56e9c1618ec2d1955881043, boot_deadline ee763ef1a85f3f3481564846e7f6b05718842848, tilt 94f05cf1b9e693500867fb9caddfbe74885fafbd, async_imu fcfe9b533db9d7fbc9d77a13a8fe2d115720353d, boot_pose_freshness 04675354a41356ffa43e45cda175c5ad07eefebe。
g++ Debian 14.2.0 x86-64 Linux:
```sh
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/boot_pose_commit_policy_host.cpp -o /tmp/ase293-run && /tmp/ase293-run
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -pthread -Iinclude tests/boot_pose_commit_policy_host.cpp -o /tmp/ase293-san && /tmp/ase293-san
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/boot_pose_freshness_host.cpp -o /tmp/ase292-reg && /tmp/ase292-reg
```
両新規試験は cases=9471 normal_ok=3746 stale=5115 tail_only=610 boot_ok=1535 box=240 legacy=240。state-gyro差0..20msを500us刻み、準備後lag0..10msを500us刻み、tail0..1msを100us刻み。state age 5ms/gyro age 20ms/boot追加期限2msの仮定。各条件でnormal/boot双方を独立算術判定と比較し全件一致。時計取得1回、通常拒否後revision/内部状態時刻維持、boot一回性、q/時刻不一致、未来時刻、UINT64_MAX近傍を追加検査。瞬時の鮮度だけなら許可するがtailを足すと拒否すべき610条件を検出。旧#292試験はblob eed171c55bcabe7f2b3e4c97b7ac915b94b9639eを照合しO2再実行、46494条件・全集計が前回一致。合成条件件数は現実の拒否率ではない。初期化seedは実BootPermit未接続。

## 資源と限界
PC sizeof guarded/legacy boxとも240B。追加永続RAM/画像バッファ0B、追加clock/lock 0、O(1)の整数比較とsnapshot/4成分照合。局所AsyncPoseStateは理論32B（最適化後stack/WCETは未測定）。仮に追加250..1000 cycles/commit、1000 commit/sなら2core合計240MHzで0.0521..0.2083%、片core0.1042..0.4167%。tail値は実機でlock内処理・copy・unlockまで含めて検証する必要がある。ホスト観測時計であり物理sample/FIFO遅延や姿勢精度の保証ではない。100deg/sの未観測角速度変化なら1msで0.1degの誤差例。ESP-IDFのcritical sectionは短く保ち、実際の再伝播は外に置く。C++実並行/TSan/CI/ESP32ビルド/実機未検証。既存既定policyと本番ファーム・基本方針は変更しない。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/1e461585c0c236dab21160afc49be86a44b2997e/include
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html (SMP critical section)

## 次
実BootReplayOwnerのprivate prepare/commit接続、permit/epoch/cursorとstate/valueの一体化、通常拒否後のIMUイベント欠落を独立gapへ伝える契約と回復、旧read禁止、FIFO物理時刻・lock tail実測、3D視覚慣性融合と特徴共用。
