# 296 厳格IMU再生の拒否理由と遅延観測による復旧可能性
2027-01-02 JST / C++11 x86_64ホスト合成試験 / 採用保留

## 問い
開始main fc723c82410f90d160fb92de18a34ef25096d4eb のREADME、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#286/#294/#295、BootEventRing/AsyncTilt/Tilt/BootReplayOwner/BootAtomicState/BootPoseCommitPolicy/BootPoseValueを監査。#295のboolは旧epoch、古い末尾cursor、失われた履歴、未来時刻、消費不能イベント、最終snapshot失効を区別できない。全拒否を物理gapとみなすと、旧候補や遅延観測による復旧可能ケースまで再初期化する。逆に全拒否を再試行すると不可逆な履歴欠落を隠す。

## 実装
BootReplayStatus/replayCheckedStatusをopt-in追加。優先順はepoch違い、cursor不整合、履歴欠落、範囲内の未来時刻、消費不能イベント、最終snapshot不成立、成功。従来bool APIは同じ成功条件に写像。ローカルworkで再生し、成功時のみcandidateを代入。理由は診断であり、ownerは現在epoch/revision/末尾と独立gapを再照合するまで状態を失効させない。history_lost/invalid_eventを現在のaccepted範囲と確認した場合はgap/reinit候補、wrong_epoch/cursor_mismatchは再取得または古い候補の破棄。future_eventは時計契約調査、final_unavailableは鮮度・無効seed等を含むため自動retryの許可ではない。期限拒否は上位commitの理由であり、このAPIはcommit/accepted cursorをまだ更新しない。

## 実際のホスト結果
変更前3ヘッダーをAPIから取得しgit hash-object一致を確認（async_imu 7f4a427962420580d31f7eee0b34e1e54e5d8a47、tilt 94f05cf1b9e693500867fb9caddfbe74885fafbd、ring 14f9d1d48f79264e4e83e631262e8252a6474c19）。g++ Debian 14.2.0-19、C++11 O2 -Wall -Wextra -Werror と O1 ASan+UBSanの両方で同結果、sanitizer報告なし。
    g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_replay_status_host.cpp -o /tmp/ase296test && /tmp/ase296test
    g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/boot_replay_status_host.cpp -o /tmp/ase296san && /tmp/ase296san

3容量(4/8/16) × 1〜12 gyroイベントの全fault位置 × 4 fault（なし/NaN/重複/gap）× 4 token（正常/旧epoch/末尾差/逆範囲）× 4読取lag（-1/0/20000/20001us）。計14976合成条件。期待分類との不一致0、bool wrapperとの不一致0、成功時逐次基準のq/時刻/補正回数/accel消費時刻一致、拒否時seedの同指標保持。
|分類|件数|
|---|---:|
|ok|248|
|wrong_epoch|3744|
|cursor_mismatch|7488|
|history_lost|2304|
|future_event|360|
|invalid_event|708|
|final_unavailable|124|
分類の件数は意図的な合成gridで発生確率ではない。拒否14728件中11232件はepoch/cursorの不一致であり、これだけでは新たな物理欠測を示さない。全state bytes比較・物理真値精度は未実施。

追加反例: seed gyro=100ms、次gyro=101ms、now=122msでfinal_unavailable。遅れて届くgyro=116msを追加すると各gyro間隔は1/15ms、最新鮮度6msとなり同じnowで厳格再生が成功、逐次参照と一致。逆にseedから21.001ms後のgyroはnow同時刻でもinvalid_event。20msは現行AsyncTiltの内部制約であり物理的な許容欠測を証明しない。前者の復旧は上位5ms等のcommit期限を満たすとは限らない。

## 資源
PC sizeof ring8=304B（#295と同じ）、追加永続フィールド/画像バッファ0、O(k)のまま。enumは結果の分類のみで追加ループなし。仮に追加分岐など100cycles/試行、1000試行/sなら240MHz dual core全体0.0208%、片core0.0417%。実行時間/WCETは未測定。分類からの再試行回数削減・再初期化率・物理精度は未評価。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fc723c82410f90d160fb92de18a34ef25096d4eb/include/boot_event_ring.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fc723c82410f90d160fb92de18a34ef25096d4eb/include/async_imu.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fc723c82410f90d160fb92de18a34ef25096d4eb/include/boot_atomic_state.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fc723c82410f90d160fb92de18a34ef25096d4eb/include/boot_pose_commit_policy.hpp
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、GC0308/BMI270。現行V1B掲載あり）
外部コード転用なし。Git直接接続DNS失敗、APIを利用。ホスト試験済みblob ring b2cc5b0314720f48a80ed68a84fbd3a06b6eac05、test 45a594d349641eebfab051e00259f741d929f4b2。

## 次
accepted cursor/state同一commit、現在revision再照合付きgap分類と期限再試行、#281/#295全回帰、旧epoch/ACK/permit、FIFO物理時刻/WCET、3D融合/特徴共有。旧全回帰、実owner統合、並行実行、CI/ESP32ビルド/実機未検証。基本方針と本番ファーム変更なし。
