# 292 実AsyncTiltと原子的公開値の二重鮮度契約
2027-01-02 JST / C++11 PCホスト試験 / 採用保留

## 問い
main afb363dbbd0cd7285003c90d020d6c4b11a43aef のREADME、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#291、BootReplayOwner、BootPermit、BootEventRing、AsyncTilt、Tilt、boot_deadlineを確認。#291は模擬State/Valueで、readはsampleUs（状態時刻）だけを検査する。実AsyncTiltは加速度イベントで前回gyroを保持して時刻を進める（最初のaccel補正がfalseでも進行し得る）。そのため状態時刻が新しくても実gyro観測が古い。単一lockでのコピーの整合性だけでは観測鮮度を保証できない。既存候補を変更せず、実AsyncTiltのsnapshotから同一q・stateUs・gyroUsを生成し、既存readのlock内で実際に取得した時計値を使って外側で両鮮度を検査する小さなアダプタを実装。追加時計読取や追加lockなし。gyroAgeは1..20000us（AsyncTilt既存上限）、stateAgeは既存read契約。これはpoint-in-timeコピーでありleaseではない。

## 再現と結果
Git直接接続はDNS失敗。GitHub API原文をPCへ転記し、git hash-objectで既存4ヘッダーのblobを照合: tilt 94f05cf1b9e693500867fb9caddfbe74885fafbd、async_imu fcfe9b533db9d7fbc9d77a13a8fe2d115720353d、boot_atomic_state aea644ab6a528ab8a56e9c1618ec2d1955881043、boot_deadline ee763ef1a85f3f3481564846e7f6b05718842848。g++ Debian 14.2.0 x86-64 Linux:
```sh
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/boot_pose_freshness_host.cpp -o /tmp/ase292-run && /tmp/ase292-run
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -pthread -Iinclude tests/boot_pose_freshness_host.cpp -o /tmp/ase292-san && /tmp/ase292-san
```
双方同一結果: cases=46494 legacy_false=8424 guard_false=0 accepted=2646 stale_commit=210 state=104 value=40 box=240。41種の状態時刻-gyro時刻差0..20ms、21種の準備からnormal commitまで0..10ms、6種の読取遅延0..25ms、3種の状態鮮度1/5/20ms、3種のgyro鮮度5/10/20ms。実AsyncTilt::freshと両年齢のoracleに全件一致、q同一、失敗時zero出力、報告済みgap後拒否、読取時計1回を確認。8424は3種のgyro鮮度要求に対する合成誤許可（独立算術集計: 5ms=3526、10ms=3145、20ms=1753）。861 normal commit中210件は実AsyncTilt::freshが既にfalseなのに既存boxが受理。読取側の追加検査はそれらを公開APIで拒否するが内部commit自体は未修正、直接read/checkoutは禁止する統合が必要。初期化は実BootPermitの静止収集を通さない試験seedで、実owner接続・並行読者は未実施。合成件数は実機発生率ではない。

## 資源・精度・限界
PC sizeof AsyncTilt104B、BootPoseValue40B（epoch/state/gyro各8B、q16B）、box240B（std::mutex含む）。gyroUsを持たない同一フィールド構成に対する増分は理論8B、#291の模擬Value48Bとの単純比較ではない。追加画像0B、O(1)、追加時計/lock 0、固定長値の一時コピー。追加100..500 cycles/読取を仮定すれば1000読取/sで2core 240MHz合計0.0208..0.1042%（片core 0.0417..0.2083%）、実機未計測。観測が古いときの物理角度誤差は別問題（未観測の角速度変化100deg/sを20ms保持すれば2degの誤差例、保証上限ではない）。時刻はhost readでありFIFO・物理取得遅延を解消しない。gyro鮮度はyaw絶対可観測性や姿勢精度を保証しない。v1Bの磁気センサ削除は公式2026-12-29更新で再確認、既存方針の機体版確認を維持。CI/TSan/ESP32ビルド/実機/実姿勢精度は未検証。基本方針、既存推定器、本番ファーム変更なし。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/afb363dbbd0cd7285003c90d020d6c4b11a43aef/include
- https://docs.m5stack.com/ja/core/AtomS3R-CAM (240MHz dual core、2026-12-29 v1B BMM150削除)

## 次
通常commitのlock内実gyro鮮度検査と期限余裕、候補state/value/permitの一体化、実BootReplayOwner private prepare接続、旧queue隔離、読者APIの直接read回避と失効/回復、1kHz/WCET/FIFO実測、3D視覚慣性融合と特徴共用。
