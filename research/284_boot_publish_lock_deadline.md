# 284 BootReplayOwnerから同期snapshotへの期限付き公開境界
2027-01-02 JST / V8合成契約試験 / 採用保留

## 問い・基準
main a8ae5afcbaf411556e8f159f785bd7907e74a5ee のREADME/AGENTS/PROJECT_POLICY/TINY_NN、研究索引末尾、#283、boot_replay_owner.hpp、boot_deadline.hpp、clone_live_snapshot.hpp、clone_live_snapshot_freertos.hpp、#130、platformio.iniを確認。#130のコピー用短いlockは既存。今回は#283の期限付き初期化と接続した場合に、lock取得待ちが期限を破らないか、通常出力と初期化のwatermarkをどう共有するかを対象とする。既存BootReplayOwner::publishのlate判定は外部mailbox lock取得を含まない。別taskへの公開までが期限なら外部に単純接続するだけでは保証できない。

## 候補契約
単一ownerが通常・初期化・invalid/resetを直列化。推定・再伝播・候補snapshot準備はlock外。mailboxと同じ連続区間epoch、前回の公開stateUs（無効化でも保持）、初期化出所、現在の品質を一つのcommitに束ねる。候補を準備する間はliveとprovenanceを変更しない。lockを取得してから単調時計を読み、bootDeadlineの残余tail（コピー・owner commit・unlockまでの上界）とepoch/watermarkを再判定。失敗では旧状態維持、matching permitは消費。成功で同一の候補をowner状態とmailboxへ反映。通常出力にも同じwatermarkを使用。resetのみ新しい非再利用epochで明示的にwatermarkを初期化、旧epochの出力を拒否する。読者は#130のpoint-in-timeコピーを使用、reset後も有効なleaseではない。clockは非再入かつ短いものを選ぶ。失敗で古い姿勢を返さない読取契約は#130を維持。
既存publishはliveを直ちに更新するので、実装にはprivate candidateを返すprepare/commitへの分離が必要。再伝播や待機をspinlock内に入れない。再伝播中にownerイベントを処理する別設計なら世代・連番もcommit時に再検査する。本案は単一ownerを前提とする。

## 実行済み合成試験
tests/boot_publish_lock_deadline_model.js のrun関数をV8上で実行。再現: node tests/boot_publish_lock_deadline_model.js （Node CLI自体は未実行）。
結果: {"cases":25200,"boundedCases":12600,"boundedAccepted":753,"boundedPreUnsafe":693,"unsafe":2163,"guardedUnsafe":0,"accepted":1728,"refused":23472,"missed":222,"overrun":405,"overrunAccepted":975,"resetCases":135,"staleRejected":30,"checks":100038}
残余0..100us、lock待ち0..200us、予約tail0..20us、実際のtail0..50us、5種の状態時刻、3 epochの直積25200条件。tailはlock取得後のcommit判定からunlock完了までと定義。実際のtailが予約内の12600条件では取得前だけの判定で693件期限超過、取得後の判定で0件。全条件では取得後でも405件期限超過（全てtail仮定違反）。実際のtailを事前に知るoracleと比べると、候補の拒否中222件は時刻/epochが妥当かつ期限内完了可能だった。reset 135条件、旧epoch拒否30件。これは抽象モデルの検査であり、実並行・C++メモリモデルの証明や発生率ではない。数値姿勢精度は評価対象外。

## 資源・計測計画
64B snapshot（#130のPC sizeofを代理値として再利用）+ epoch/watermark各8Bを別管理する場合の追加データ概算16B、lock/整列/追加品質情報は別途。既存mailboxのepochを共用すれば重複保持は不要。画像バッファ追加0B。200Hz公開+1000Hz読取=1200 lock区間/s、1区間250/1000/5000 cyclesと仮定すると240MHz片core換算0.125/0.5/2.5%、2core合計0.0625/0.25/1.25%。1区間1.04/4.17/20.83usは無競合の仮定、競合spin・割込遅延・キャッシュ等は未計測。期限に必要なのは平均ではなくlock取得後のtail上界。待ち時間/保持時間/期限棄却率を別集計し、カメラ共用時のp99/maxを計測する。clockの1us量子化、割込、周波数変更を考慮した余裕が必要。ソフトウェアのみで厳密WCETを保証したとはしない。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.2/esp32s3/api-guides/freertos-smp.html (SMP spinlock、短いcritical section)
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html (esp_timer_get_time、deep sleepでリセット、現在版であり固定SDKの動作保証ではない)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a8ae5afcbaf411556e8f159f785bd7907e74a5ee/include/boot_replay_owner.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a8ae5afcbaf411556e8f159f785bd7907e74a5ee/include/clone_live_snapshot.hpp

## 次
C++11で既存mailboxのlock/clockを抽象化した期限付きcommit候補、通常出力/invalid/resetとの同一watermark、実thread競合と拒否時状態保持、固定SDKビルド・実機tail計測。取得段階FIFO欠測と3D/1kHz/視覚融合は引き続き未検証。基本方針・本番コードは変更しない。
