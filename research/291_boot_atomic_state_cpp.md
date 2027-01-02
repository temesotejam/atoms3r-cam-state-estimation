# 291 単一lockの姿勢状態・公開値・欠測失効境界
2027-01-02 JST / C++11 PCホスト試験 / 採用保留

## 問いと設計
main 8b0b7e87ad75a234a5c1781aab02c7b895e7a41e のREADME/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#286/#290、BootReplayOwner、BootTimedMailbox、BootGapFence、BootEventRing、boot_deadlineを確認。#290の独立フェンスと#285のmailboxを別lockで接続すると、欠測通知後も既公開値を読める区間が残る。通常更新も古い候補を復活させ得る。単一lockにprivate StateとValue、epoch/generation/ack/revision/key/watermarkを集約した独立候補を試す。既存コードは変更しない。重い計算はcheckout/prepare後にlock外で実行、通常更新はkey=0、boot候補は許可keyをstampに結合する。commit時の同一revision/世代/epoch、時刻、期限を照合し、成功時だけState/Valueを同時代入。検出済みgapは同じlockでValueを失効、連続性を切り、ACKだけでは復活しない。より新しい有効bootでのみ再開し、同epochのwatermarkを保持。取消後の旧stampを新keyに付け替えても拒否し、新許可を消費しない。新epoch resetはwatermarkを初期化。revision/generation最大値では新commitを拒否する設計だが、縮小型での飽和回帰は未実施。

## 再現と結果
g++ Debian 14.2.0 x86-64 Linux、boot_deadline.hpp はmain blob ee763ef1a85f3f3481564846e7f6b05718842848 と一致。Git直接接続はDNS失敗、API原文を転記してblob照合。新規2ファイルを以下で実行:
```sh
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/boot_atomic_state_host.cpp -o /tmp/boot-atomic && /tmp/boot-atomic
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -pthread -Iinclude tests/boot_atomic_state_host.cpp -o /tmp/boot-atomic-san && /tmp/boot-atomic-san
```
両方PASS。7種類のprepare後事象×8待ち時間×4観測時刻×6残期限=1344合成条件、基準判定と一致（48許可/1296拒否）。拒否時は通常更新/取消なら既公開値と状態を保持、gap/resetなら失効を保持。旧候補再使用拒否、ACK後の通常更新拒否、watermark逆行拒否、新bootによる復旧、旧key付替拒否。別途通常commitとgapの実2thread競合を各500回実行、join後の有効snapshot残存0。並行読者の全順序や線形化の証明ではない。仮想時計であり実期限は保証しない。

## 資源と制約
PC sizeof: 模擬State104B、Value48B、stamp32B、box248B（mutex40B、State/Value152B、管理/padding56B）。追加画像0B。commitのpayloadコピー152B（32bit換算38語）、通常checkoutでState104Bを別途コピー。実AsyncTiltへの接続は未実施。追加のlock内処理を250〜1000cycles/回と仮定すると、normal 1kHz + checkout 1kHz + read 1kHz = 3000回/sで全2core合計0.15625〜0.625%（240MHz×2）。1コア換算0.3125〜1.25%。clock、競合、割込、reset、実演算のコストは含めない。O(1)固定payload操作。候補用State/Value/stampの184Bはboxとは別、スタック/ABIを実測すること。品質は保守的に全姿勢を失効する試案で、連続性/精度の比較未実施。ACK前の旧入力排出、候補state/valueの同一推定由来、stampを計算前に取得すること、boot期限・keyと実permitの結合はcaller契約。未報告物理欠測、既に取得済みのsnapshotの遡及取消、実owner feed/replay中のrevision更新は対象外。readはpoint-in-timeコピーでleaseではない。clockはbounded/non-reentrantを要求。単一lockに長い処理を持ち込まない。実機・CI・TSan・既存全回帰・ESP32ビルド・実姿勢精度は未検証。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/8b0b7e87ad75a234a5c1781aab02c7b895e7a41e/include
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html （SMP spinlockと短いcritical section）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core）

## 次
実BootReplayOwnerのprivate prepareと本境界の接続、実AsyncTiltの同一snapshot生成・stamp/permit/timing結合、旧queue隔離とACK、revision飽和/reader回帰、単一ownerのWCETと1kHz負荷・実FIFO、3D視覚慣性融合とカメラ共有。基本方針・本番ファームは変更しない。
