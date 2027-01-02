# 297 姿勢stateとaccepted cursorの同一commit・旧診断の失効防止
2027-01-02 JST / V8上の逐次インターリーブ合成モデル / 採用保留

## 問いと監査
開始main 42d036ce3ee0837f81101cba4195523ca4a588ae のREADME/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#296、BootAtomicState/BootReplayOwner/BootEventRing/BootPoseCommitPolicyを確認。BootAtomicState::storeはstate/value/mark/revisionを同一lockで更新するがaccepted cursorを持たない。BootReplayOwner::recordは独立nextを持つが通常commitと統合されていない。リングのreplayCheckedStatusは開始/末尾cursorを検査する一方、候補のcommitまでは保証しない。accepted cursorを外で別更新する設計を仮定し、個々の更新をロックしてrevision再照合しても状態とcursorの組が壊れる反例を調べる。これは現行コードの実機バグ認定ではない。

## 合成試験（実行済み）
8イベントの整数加算を姿勢伝播の代理とし、独立基準を prefix sum とする。Aは最初aイベントを反映、Bはcheckoutしたstate/cursorから固定末尾bまで再生。Aのstate書込とcursor書込、Bのcheckoutとcommitの順序をそれぞれ保持した全6順序、a=1..4、b=a+1..8、3整数系列。両方式ともrevisionを確認し、分割方式はAのcursor書込でもAのstate書込後revisionを再確認する。atomic方式はAのstate/cursorを同一stepで更新しaをno-opとする。Bは双方でstate/cursorを同時更新。
|指標|分割|同一commit|
|---|---:|---:|
|途中または最終state/cursor不整合を含む条件|305|0|
|不整合checkout|122|0|
|不整合B commit|61|0|
各396条件。例えば ABba（A state→B checkout→B commit→A cursor）ではAの反映済みイベントをBが二重加算し、A cursor更新はrevision不一致で拒否されてもBの誤ったstateは残る。実角度の誤差量ではない。

診断側は7状態×epoch/generation/revision/accepted cursorの変更有無16組=112条件。history_lost/invalid_eventを無条件gap化する方式は32件（旧stamp 30件含む）、同一stamp照合方式は2件（旧stamp 0件）。このモデルは現行末尾と独立gapが既に検証済みという仮定。stamp一致は必要条件であり物理欠測の十分条件ではない。final_unavailableはretryの自動許可でない。実行はJavaScript V8、実thread/実AsyncTiltではない。再現: node tests/boot_accepted_cursor_atomic.js。

## 設計候補・資源
stateと公開value、accepted.next（epochは既存stampと共有）、revisionを同一lock内の一回のcommitで更新。checkout時にも同一組をcopyし、candidateが反映した正確なendをbind。独立ingress末尾はacceptedと区別し、物理gap時には既存世代失効を用いる。古い診断のgap化は現epoch/generation/revision/acceptedと対象範囲・独立gapを同一lockで再検査。最新ingressが伸びた場合の再生/待機判断は別途契約が必要。重い再生はlock外。64bit cursorを1本追加するなら永続8B（padding未計測）、tokenへの開始cursor 8B、候補末尾8B、画像追加0。追加比較・copyはO(1)。仮に1000回/s、100–500 cycles追加なら240MHz dual-core全体0.0208–0.1042%（片core 0.0417–0.2083%）。実測/WCET/lock待ちを含まない。イベント再生O(k)は別。ESP-IDF SMPでは片coreの割込み禁止だけで排他できない。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/42d036ce3ee0837f81101cba4195523ca4a588ae/include/boot_atomic_state.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/42d036ce3ee0837f81101cba4195523ca4a588ae/include/boot_event_ring.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/42d036ce3ee0837f81101cba4195523ca4a588ae/include/boot_replay_owner.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/42d036ce3ee0837f81101cba4195523ca4a588ae/include/boot_pose_commit_policy.hpp
- https://docs.m5stack.com/en/core/AtomS3R-CAM
- https://docs.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-reference/system/freertos_idf.html
外部コード転用なし。

## 次
C++11実AsyncTiltのaccepted cursor付きstate/value/commit、候補末尾と独立ingress watermark結合、期限拒否後の再生、旧診断の対象範囲再確認、#281/#295/#296回帰、並行試験、FIFO時刻/WCET、3D融合と共有特徴抽出。C++統合、実スレッド、CI/ESP32ビルド、実機・物理精度未検証。基本方針・本番ファーム変更なし。
