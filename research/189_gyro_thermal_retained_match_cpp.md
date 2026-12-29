# 189: 保持姿勢のコピーなしretained ticket再検査

2026-12-29 JST。開始main b103bb6cbd79407593240eac4223c4d32e1952cb。README.md、AGENTS.md、docs/PROJECT_POLICY.md、docs/TINY_NN.md、研究索引、#187/#188、実retained slot/latch/pose snapshot、owner lifetime、policy revision、数値ゲートを確認。#187の短時間commitに必要なmetadata APIを先に追加する。既存read、publish、基本方針、本番ファームウェア、CIは変更しない。

## 問い・実装

予測利用時に現行のexact ticket()と古い保持姿勢のticketを比較すると、正常IMU advance後にもまだ有効な保持姿勢を誤棄却する。従来の正しい検査はslot.read(now,snapshot)してから返された保持標本のticket全4項目を照合する方法だが、姿勢本体を必要としないcommit時にもsnapshotをコピーする。CloneThermalRetainedSlot::matchesRetained(expected,now)を追加し、保持ticket照合、gyro/thermal/built時刻の鮮度、retained latchの認可を直接検査する。既存readと同じ鮮度・latch判定を再利用し、浮動小数点の再検査や再積分をしない。信頼済みpublishの検証と同一owner内での標本識別が前提。これはowner ID、policy revision、prepare期限、誤差上限の検査や物理出力の原子性を代替しない。それらと出力mailboxへの短い論理commitを同じ直列化点で扱う必要がある。コピー済みデータは失効時にも自動消去されない。

## 実C++ホスト回帰

ローカルgit ls-remoteはDNSエラー。GitHub連携で取得した開始mainの3ヘッダを転記し、git hash-objectで全3件一致:
- clone_thermal_quality_latch.hpp 7aee4aa9ae99c42e049f96739a58dd393dc195ba
- clone_thermal_retained_latch.hpp 13e0da49280e6080f0675e53907b6dcaefe0af26
- clone_thermal_retained_slot.hpp 23ad947716cfa3c48af644ca28069ca8852ade6b

実slot/latchを使用。実snapshotと同一フィールド構成のfixtureを選択（実snapshotヘッダの全依存をホストに取得していない）。実型モードもコードに用意したが未ビルド。再現:
```sh
g++ -std=c++11 -Wall -Wextra -Werror -O2 -DASE_RETAINED_MATCH_FIXTURE -Iinclude tests/clone_thermal_retained_match_host.cpp -o /tmp/match && /tmp/match
g++ -std=c++11 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -DASE_RETAINED_MATCH_FIXTURE -Iinclude tests/clone_thermal_retained_match_host.cpp -o /tmp/match-san && /tmp/match-san
```
両者PASS。同一結果:
```
scenarios=270 checks=20790 accepted=633 ordinaryAdvanceOld=87 wrongTicketAccepted=0 snapshot=96 slot=144 ticket=32
```
3時刻（UINT64_MAX近傍含む）×3 gyro期限×3 thermal期限×10イベント、各11読時刻×7 ticket候補。通常advance、置換、gap、close、stale、現行失敗、anchor、rebase、duplicate、時刻逆行、期限近傍を含む。既存read+ticket照合との不一致0、通常advance後に旧保持ticketが許可された照合87。wrongTicketAcceptedは試験中の改変候補（現exact ticketと一致するものを除外）の受理カウンタ。全633は重複候補を含む照合件数、独立実機標本数ではない。既存readを基準とした同値性回帰であって、read自体の安全性の独立証明ではない。更新header blob 625ec286ab5b1a1d6a5fae25b723e4b44d2f9a53、test blob fff7fb5c52eaa75a504fde4d21131ed1ab5a11d0。

## 資源と制約

PC sizeof: fixture snapshot 96B、slot 144B、ticket 32B。追加永続状態0B、画像バッファ0B、動的確保0、O(1)整数比較。従来のsnapshot再コピーが実際に発生すると仮定すれば1kHzで96,000B/s（200Hzで19,200B/s）の論理コピーを除ける。実コンパイラが未使用フィールドのコピーを消去する場合は削減が小さくなるので、CPU時間・バス帯域・最大割込遅延の改善は未測定。姿勢値・誤差上限は変更しない。ESP32-S3 ABI、コア間競合、キャッシュ、RTOSロック待ち、CI、実機未検証。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b103bb6cbd79407593240eac4223c4d32e1952cb/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b103bb6cbd79407593240eac4223c4d32e1952cb/research/187_gyro_thermal_prepare_commit.md
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html （2026-12-29確認、SMPの短い排他区間。固定SDKとの版照合未実施）

次: #188 policyと発行budget・owner付き予測envelope、P/U期限、今回のmatchesRetainedを組み合わせたC++ prepare/commit。実snapshot型、同一bootでのowner/slotの一対一結合、時計取得位置、mailbox以降の物理出力遅延、実RTOS/CI/ESP32ビルドを別途確認する。
