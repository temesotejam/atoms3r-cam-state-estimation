# 285 期限付きsnapshot mailboxのC++11候補と並行読取試験
2027-01-02 JST / PC host / 採用保留

## 問い・基準
main 7c5d16c10b22c9a394543cc2f07fdc417fc341a5 のREADME/AGENTS/PROJECT_POLICY/TINY_NN、研究索引末尾、#284、boot_replay_owner.hpp、boot_deadline.hpp、clone_live_snapshot.hpp、clone_live_output.hpp、FreeRTOS lock adapter、platformio.iniを確認。#284のロック取得後判定・通常出力とinvalid/resetのwatermarkを独立C++候補にする。既存ownerのprepare/commit分割と本番接続は今回は行わない。

## 実装
include/boot_timed_mailbox.hpp: 固定容量の単一writer・複数task読者用。通常publishとtimed publishが同じepoch/markを共有。invalidateでは値を消すがmarkを残す。resetは厳密に増加するepochのみ受理。timed publishは取得後に時計を読み、entryからの逆行、未来sample、epoch、mark、既存bootDeadlineの3境界とtail予約を検査してから値をコピーする。拒否時に既存値を変更しない。読者は値コピー後にlock外でage/epochを検査。失敗時はゼロ初期化値（Value{}が無効であることが前提）。読み取りはleaseではない。Valueはtrivially copyable、短い非再入valid()/clock、lockは非throwを前提。通常publishはsampleの未来検査をcallerに委ねる。等時刻の再公開を許すため順序とpermit消費・取消・準備値の一回性はcaller責務。初期化の出所と現在品質はpayloadに同梱する案で、試験値は物理姿勢ではない。推定器側commitとの原子性は未実装。

## 実行した試験
g++ 14.2.0, Linux x86_64, C++11。既存boot_deadline.hppのローカルblob ee763ef1a85f3f3481564846e7f6b05718842848 とGitHub一致。再現:
```sh
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/boot_timed_mailbox_host.cpp -o /tmp/mail && /tmp/mail
g++ -std=c++11 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -pthread -Iinclude tests/boot_timed_mailbox_host.cpp -o /tmp/mail-san && /tmp/mail-san
g++ -std=c++11 -g -O1 -fsanitize=thread -no-pie -pthread -Iinclude tests/boot_timed_mailbox_host.cpp -o /tmp/mail-tsan && /tmp/mail-tsan
```
全3実行PASS。初回コンパイルでinitializer_list不足を検出し修正後実行。
合成6720条件、受理384/拒否6336、oracle不一致0。各条件で公開値・旧epoch・invalidate後のmark維持を検査。追加で時計逆行とUINT64_MAX近傍を検査。
実thread: std::mutex、1 writer/2 readers、50000公開、1612回無効化、200000読取試行。正常コピー197289(O2)、197311(ASan/UBSan)、194890(TSan)、整合性違反0、sanitizer報告0。成功読取数はスケジューリング依存。実thread部分は通常publish/invalidateであり期限の実時間やreset競合を試験していない。合成期限試験はFakeLockと仮想clock。姿勢精度/target spinlock/WCETを検証したわけではない。

## 資源
PC sizeof Value=48B, std::mutex=40B, mailbox=104B（epoch/mark 16B）。画像追加0B。対象で64B実snapshotを使用するなら同じlock+payloadに対し16Bフィールド増、実ABI/追加origin等は未測定。publish/readは固定サイズコピー、計算量O(1)、動的確保なし（lock実装依存）。仮に200Hz publish+1000Hz read、250/1000/5000 cycles/区間、240MHzなら片core追加0.125/0.5/2.5%、2core合計0.0625/0.25/1.25%。これは前回と同一仮定の理論試算で、spin待ち/実clock/割込を含まない。tail上界は保証しない。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （spinlock、短いcritical section、blocking禁止）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （単調時刻、deep sleep後リセット）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7c5d16c10b22c9a394543cc2f07fdc417fc341a5/include/boot_deadline.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7c5d16c10b22c9a394543cc2f07fdc417fc341a5/include/boot_replay_owner.hpp

## 次
BootReplayOwnerの候補準備とcommitを分離し、permit消費・実推定状態・mailboxの一致を同一ownerで検証。通常出力の未来時刻検査、等時刻の順序・reset競合、実SDK clock/lockのtail計測、FIFO欠測、3D視覚慣性融合。CI/ESP32ビルド/実機は未検証。基本方針・本番ファームは変更しない。
