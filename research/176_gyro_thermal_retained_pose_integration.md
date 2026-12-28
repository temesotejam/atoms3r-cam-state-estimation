# 176: 実snapshot builder・保持slot・姿勢外挿の接続

2026-12-28 JST。開始main 4e414c95c753eb6a71389f6d5ea2eb8a976cd954。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引末尾、175報告、173/175実コードと依存headerを確認。基本方針と本番firmware、CIは変更しない。

## 問いと変更
175のslotは私有latchで認可するが173のbuilderはexact latchを要求するため、別latchを並行管理すると世代の不整合が起き得る。既存slotに同期buildAndPublishを追加し、信頼されたowner callbackのみにconst exact latchを渡す。別latchは不要。実history→温度補正済みreplayとendpoint rate→実ThermalPoseSnapshot→保持slot→既存extrapolatePoseを新headerで接続。通常advanceで旧snapshotがまだ有効な場合、173のexact-current予測関数を再利用すると拒否するため、slot.readで認可した私有copyに直接170外挿を適用する。元ticketとsample時刻、予測target時刻を保持する。予測予算拒否は保持姿勢失効ではない。履歴/anchor/residualの同一owner provenance、単一serialized owner、callback非再入・参照非持出しが前提。旧ticketはbuilder前に拒否するがduplicate current ticketではbuilderが再実行される可能性がある。現在のnowは論理時刻であり、長いreplayの実完了時刻で再検査する実装が必要。

## ホスト検証
ローカルgit cloneはDNS解決失敗。GitHub connectorから再構成した依存8 headerの変更前blobを照合（tilt 94f05cf、history b4b1779、live ca2f597、snapshot 71f8089、extrapolation 5653ecf、quality latch eb82aa4、retained latch 13e0da4、slot 63763ea）。変更後3ファイルもmain再取得blobと一致。
```
g++ -std=c++11 -O2 -Wall -Wextra -pedantic -Iinclude tests/clone_thermal_retained_pose_host.cpp -o /tmp/pose176 && /tmp/pose176
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/clone_thermal_retained_pose_host.cpp -o /tmp/pose176san && /tmp/pose176san
```
両方: cases=2400 built=2200 reads=456 predictions=360 retained=168 budgetReject=96 slot=144 snapshot=96 prediction=72。assert全通過。温度観測lag 0/50/100us、gyro期限100/200us、温度期限100/300us、build delay0/5us、10イベント、10読取時刻の直積。正常advance/旧ticket試行後の168予測成功（exact-currentでは旧sampleを拒否）。96条件で予算拒否しても元slotは読取可。独立期限、失敗barrier、gap、rebase、再anchor、duplicate、出力不変を確認。定角速度3軸、試験用のdouble sin/cos stepで生成した姿勢と予測のベクトル部を各成分1e-7以内で照合。これは実機精度や運用採用率ではない。時刻境界は人工条件で実際の運用周期・期限を推奨するものではない。本番nominal kernel未使用。

## 資源
PC sizeof slot144B（175のfixtureと同じ）、実snapshot96B、tagged prediction72B。永続保持領域の増加0B、動的確保なし、画像追加0B。builderには一時96B candidate等、予測には96B copy+40B PoseExtrapolation、stack全体は未計測。読み取り/予測はO(1)、builderの履歴replayはO(N)、固定16標本。read/publish各300cycles、外挿500cyclesと仮定した400Hz公開・1kHz予測なら920000 cycles/s、240MHz片core0.3833%、全体0.1917%。replay/lock/OS/メモリ帯域/実cycle未計測。独立したreadと外挿をlock外で行う将来の分割には、copy後の失効競合の対策が要る。今回の同期builder/予測wrapperをそのままspinlockで囲わないこと。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-28確認、ESP32-S3 240MHz dual core）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4e414c95c753eb6a71389f6d5ea2eb8a976cd954/include/clone_thermal_pose_snapshot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4e414c95c753eb6a71389f6d5ea2eb8a976cd954/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4e414c95c753eb6a71389f6d5ea2eb8a976cd954/include/clone_pose_extrapolation.hpp

次: owner寿命nonce/旧producer隔離、実完了時刻での再検査とduplicate preflight、161残存C++回帰、168coalescing・copy/失効競合、実nominal kernel、RTOS/ESP32 cycle・CI・実機検証。実機未接続。
