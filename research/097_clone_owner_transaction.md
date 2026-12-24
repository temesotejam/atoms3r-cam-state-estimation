# 097: owner dispatchとclone状態の一体化（C++）
2026-12-25 JST。開始main ab6a50cfec28a3fd80e526bf5e7bc1cf03fa40f1。README/AGENTS/PROJECT_POLICY/TINY_NN、索引、093/096、mailbox/transport/lifecycle/visual_commit/atomic_propagation/visual_jacobian、既存pair回帰とCIを確認。096 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51612880399 は全24ジョブ成功（owner-queue-smokeビルド含む、実機実行ではない）。
## 問い
queue送信失敗時にclone時刻/参照/共分散を不変とし、送信成功後はP全体のバックアップなしで状態を確定できるか。期限切れ/epoch変更時も物理bankの再利用をACKまで禁止できるか。
原典: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html (xQueueSend/Peek/Receive、値コピー・待ち0)、https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)。2026-12-25閲覧。上流SHA未固定、外部コードコピーなし。
## 実装
clone_owner_transaction.hpp は実mailboxと実lifecycle/nominal/P/visual commitを接続するowner-only adapter。begin候補は104Bのmetadataコピーとsnapshotのみ。送信失敗時にP/nominal/metadataを変更しない。成功後は検査済みの次元に対してaugment（seed 6→9、pair 9→12）、nominalとmetadataを確定。workerはimmutable snapshotのみ受け取り、ownerの途中状態にアクセスしない。回転行列D/Cの妥当性を確認するが、実poseとの一致・gyro bracketはcallerの契約。期限切れ/epoch resetでdiscardVisualによりlogical cloneを消し6状態へ戻す。epoch resetはIMU本体の再初期化ではない。旧workerはACKまでdrain、次回seedで物理bankを置換する。transportが時刻/keyを検査した後、full ticketが不一致ならskip昇格ではなく保守的invalidate。正常seed、pair accepted/skipped、bank不整合、logical/壁期限を区別。queue_fault等はcallerが視覚停止する契約。ACKはlease解放後に送るcaller契約でまだ実workerには未接続。診断統計monitorへの通知も未接続。
## 回帰設計
tests/clone_owner_transaction_host.cpp: 8異常/正常モード×11時刻=88条件を予定。seed/pair送信失敗時のPと参照維持、ACK送信失敗再送、正常補正/skip、full ticket/銀行世代不一致、expire/reset drain、受信時期限超過、次seedを検査する。独立FakeQueue直列モデル、実IMU軌道でなく合成共分散。CIに追加。ローカルGitはDNS解決失敗、実C++コンパイル・実行はこの回未実施。新CI未確認。精度・実機RAM/CPU未測定。
## 資源（理論）
active snapshot 128Bの追加永続領域。beginの一時metadata104B＋snapshot128B=232B主要領域（mailbox内部64B staging、ABI/padding/stack別）。P 12×12 float=576Bの全バックアップ不要。seedのaugment/clearはinactive領域等への固定ストア、pairは2×9×3+9=63複製ストアとinactiveゼロ（12状態では0）。診断付きJoseph scratchは既存。30Hzでmetadata+snapshotを各1回コピーとした場合6960B/s相当（他のコピー別）。仮に追加処理3000cycle/frameなら30Hzで240MHz×2比0.01875%、回転検証・コピーの実cycle/OS込み負荷は未測定。追加画像バッファ・動的確保なし。新しい精度改善は主張しない。
## 次
新CI確認、実worker bank/lease ACK接続、撮影通知とgyro bracket、D/Cの実pose算出、遅延状態からの最新姿勢予測、長時間3D評価。既存実機経路・基本方針は不変。
