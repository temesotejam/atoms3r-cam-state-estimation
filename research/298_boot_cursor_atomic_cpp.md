# 298 実AsyncTiltのaccepted cursor同一commit候補
2027-01-02 JST / ホストC++11 / 採用保留

## 問い
#297の分割更新反例に対し、既存BootAtomicStateのStateにAsyncTiltとaccepted.nextを同居させ、厳格再生の成功時だけ同一commitする。開始main 55e6f1619af6c84b673f6917508527fc650a7ce1 の基本4文書、進捗索引、#297、BootAtomicState、BootReplayOwner、BootEventRing、BootPoseCommitPolicyを確認。既存コード変更なし。

## 候補
BootCursorAtomicはcheckoutの同一stampとstateを使い、独立ingress末尾まで厳格再生し、内部state・cursor・公開姿勢・revisionを一体更新する。通常拒否でcursorを進めない。空範囲はrevisionを消費しない（ただし鮮度/履歴を先に検査）。時計逆行を拒否。ringは単一ownerが直列管理しadvance中に変更しない。独立ingress末尾はpush失敗も数える必要がある。結果のstamp/範囲は診断用であり、それだけでgap化してはならない。boot seedとcutの対応はcaller責任。bootの事前検査拒否はpermitを消費しないのでcallerがcancel/expireする必要あり。

## 実行結果
g++ 14.2.0、C++11 O2 -Wall -Wextra -pedantic、別途O1 ASan+UBSanの両方PASS。依存7ヘッダを開始mainから取得しローカル復元、git blob SHA一致。試験は実AsyncTiltを使う合成観測。n=1..8、split=1..n、lag=0..6000us/500us、tail=0..1000us/250us、2340条件。1msごとにgyro/gyro/accel。stateAge=5ms、gyroAge=20ms。初回許可1764、拒否576。拒否576件全て後続試行で逐次処理基準と全q成分・状態時刻・gyro時刻・補正回数一致。初回拒否時state/cursor/revision維持。追加の独立末尾不一致・履歴消失・commit前gap注入・時計逆行を拒否。gap注入は同一threadのclock callbackによる順序モデルで実並行ではない。

重要な制限: retry時刻を最後の観測時刻へ設定するため、初回時刻より逆行する条件がある。これは別時刻設定による状態遷移・再生一致試験であり、実時間の復旧率や単調時計下の576件復旧を意味しない。現実的な単調時計/追加観測到着の復旧率は次回。基準は同じ推定器の逐次処理であり物理真値ではない。

再現:
```sh
g++ -std=c++11 -O2 -Wall -Wextra -pedantic -Iinclude tests/boot_cursor_atomic_host.cpp -pthread -o /tmp/ase298 && /tmp/ase298
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/boot_cursor_atomic_host.cpp -pthread -o /tmp/ase298san && /tmp/ase298san
```

## 資源
PC sizeof: AsyncTilt+cursor 112B、box248B（旧240B、+8B）、診断戻り値56B。ring追加なし、画像追加0B。再生O(k)、cursor管理O(1)、入口clock1回追加。毎秒1000試行で追加100–500 cyclesと仮定すれば240MHz dual-core全体0.0208–0.1042%（片core0.0417–0.2083%）。再生、clock、lock待ち、WCET、スタック実測を含まない。M5Stack公式240MHz仕様を使用。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/55e6f1619af6c84b673f6917508527fc650a7ce1/include
- https://docs.m5stack.com/en/core/AtomS3R-CAM
外部コード転用なし。

## 次
単調時計下での追加観測到着と期限復旧を試験、実ownerの独立ingress末尾・gap診断のstamp/range再照合とboot cut provenance統合、実並行試験、#281/#295/#296回帰、FIFO時刻/WCET、3D融合・共有特徴抽出。CI/ESP32ビルド/実機/物理精度未検証。基本方針と本番ファーム変更なし。
