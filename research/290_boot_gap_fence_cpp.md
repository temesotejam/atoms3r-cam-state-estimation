# 290 独立gap/取消フェンスのC++11候補
2027-01-02 JST / PCホスト試験 / 採用保留

## 問いと設計
main 4d064fdea3933ab06ec965d72006b0def431baad のREADME/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#289、BootReplayOwner/BootTimedMailboxを確認。#289の独立gap世代と取消契約をC++11で表現し、古い取消で現行取消を上書きしないこと、ACKの間に追加欠測が起きても失わないこと、世代折返しを防げるか確認する。単一active keyと単調lastKeyを用い、現行key以外の取消は無効。gapはactiveを無効にし、ACKは観測した世代が現在と一致するときのみ受理。最大世代は予約された失効状態とし、同じepochでは復旧しない。resetはより大きなepochのみ許す。commitは同一lock内でトークンを照合し、一回消費してbounded noexcept callbackを実行。callbackがfalseなら候補を消費するが推定器状態は変更しない契約。外部ownerは旧入力の排出・隔離を済ませてからACKし、候補計算を直列化し、重い再伝播をlock外で実行する。トークンは内部の信頼されたownerだけが扱い、認証用途ではない。

## 再現
g++ (Debian 14.2.0-19) 14.2.0, x86-64 Linux:
```sh
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/boot_gap_fence_host.cpp -o /tmp/gap-fence && /tmp/gap-fence
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -pthread -Iinclude tests/boot_gap_fence_host.cpp -o /tmp/gap-fence-san && /tmp/gap-fence-san
```
assertを有効にする。O2/ASan+UBSan各PASS。6操作の全順列720×有効mask8=5760条件、正当commit2700、拒否3060、順序oracle不一致0、再使用拒否。旧epoch gap/旧key取消は無効。追加gap後の古いACK拒否、現行ACK成功、失敗callback消費、uint8_t縮小世代1..255と飽和・新epoch回復を確認。別途実2スレッドgap/commit競合各1000試行、書込数と返却値一致、join後の旧トークン再使用拒否とACK必須を確認。O2の競合commit受理190/1000、sanitizer470/1000は実行順依存の観測値であり性能/確率評価ではない。この並行試験だけでは線形化の完全証明にならず、TSan未実施。物理的欠測が検出される前の公開を防止できない。

## 資源
PC sizeof gate=80B（mutex40B、状態とpadding40B）、token24B。追加画像buffer 0B、操作O(1)。240MHz×2で仮に1秒1200回、追加250〜1000cycles/回なら全2core時間0.0625〜0.25%。lock待ち・callback・driver・通常姿勢品質失効を含まない仮定であり実機値でない。通常姿勢精度の評価なし。将来の統合では既存mailboxのlockを重ねて取得せず、単一の線形化境界と読取snapshotを設計する。noexceptだけで処理時間や副作用は保証できない。未実装の期限/revision/実owner一体commitと公開済み品質の失効は別途検証する。

## 原典
- Espressif ESP-IDF v4.4.5 SMP: https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （別coreの排他はspinlock、critical section内はblocking/yield禁止）
- C++標準ライブラリmutex解説: https://en.cppreference.com/w/cpp/thread/mutex/unlock （同一mutexのunlock/後続lockの同期関係）
- M5Stack現行機種仕様: https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHzデュアルコア、V1Bも掲載。基板実機未確認）
- 基準main: https://github.com/temesotejam/atoms3r-cam-state-estimation/commit/4d064fdea3933ab06ec965d72006b0def431baad

## 次
BootReplayOwnerのprepare/commit分離と本gateの結合、BootTimedMailboxを含む単一lockの公開状態、通常姿勢品質失効、実FIFO/ODR/取得時刻・WCET、実機・3D視覚慣性融合。CI、ESP32ビルド、実機、実姿勢精度未検証。本番コードと方針は変更しない。
