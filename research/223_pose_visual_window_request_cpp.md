# 223 観測窓要求 C++11・既存画像プールへの接続
2026-12-30 JST / 開始main 69471538504760a977b051f57d9774d434fd1bf2

## 問い
#222の要求ID束縛を、実LockedCameraPoolのexact leaseと組み合わせ、片側再試行・frame切替・旧窓からの誤帰属を防げるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引の最新部分、#222・実group・pool試験・CIを確認した。#222最終commitのpush workflow runsは空（CI成否不明）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/69471538504760a977b051f57d9774d434fd1bf2/include/pose_visual_group.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/69471538504760a977b051f57d9774d434fd1bf2/include/locked_camera_pool.hpp (blob fd29a90f126a034c47697c575bca17557401b1cb)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/69471538504760a977b051f57d9774d434fd1bf2/include/shared_camera_pool.hpp (blob eea9fdc6f21dd81b906eead61a07e3bdbc0a5da1)
- https://docs.m5stack.com/en/core/AtomS3R-CAM — 240MHz×2、GC0308最大30fps、公称。
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html — us単調時計候補、deep sleep復帰時は原点変更。固定SDKでの測定・driver stampとの一致は未確認。

## 契約
既存PoseVisualGroupは残す。独立PoseVisualWindowRequest、単一scheduler/consumer・2worker、同一lockで要求更新と消費を線形化。window、request serial、frame seq+stamp、attempt ticketを照合する。closeは新規作業を止め、in-flightのfinishまで次窓を開かない。stopは終端。drainedはworker ticketゼロでありtask joinではない。較正/時計domain変更はclose→drainを前提とし、frame seqがリセットされる場合は安全に新ownerを生成する必要がある。owner寿命を超えたticket使用は禁止。64bit serial枯渇時は停止する。予算判定は差分比較で加算overflow回避。lease取得後と解放後に時刻を再検査。実演算中はowner lockなし、強制lease解放なし。結果コピーはmetadataの一度消費であり姿勢更新の原子性は未実装。
追加決定: 1窓1channel最大2開始（初回+1再試行）。同frame成功側は保持し失敗側のみ再試行。新frame切替には両側の残り回数が必要。exact missも1回と数える。これは演算の厳密な時間上限ではなく試行数上限。新窓は前要求より新しいseqのみ許可し、#222の低FPS制約を維持。必須ペアだけを想定し、任意処理は待たない設計方針を維持。

## ホスト実行
Debian g++ 14.2.0、C++11、-O2 -Wall -Wextra -Werror -pthread、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie の両方で実行。clone/rawはDNS失敗、API取得したpool 2 headerのローカルgit blob SHA一致。
- tests/pose_visual_window_request_host.cpp: 各4608条件、独立した採用期待式と重複拒否9216比較、81採用（初回片側以上失敗からの回復48）。期限/鮮度等号、古ticket、close中drain、試行上限等の追加assertもPASS。quality/missはこの単体試験では同じ失敗入力を使用。
- tests/pose_visual_window_request_pool_host.cpp: 各40fixture、560 publish、同frame再試行20、新frame切替20（実pool exact miss20、work呼出なし）、40採用。2worker同時保持時の停止/期限超過80 worker棄却、320 publish成功、lease解放・drain・payload先頭byte維持。4B合成frame、時計は仮想、意図的な順序制御で自由競合網羅ではない。
- sizeof (x86-64実測): owner 240B、ticket 48B、Pair 64B。旧#220 owner248Bとは機能/API差があり8B削減を同等性能と主張しない。追加画像0B、固定2channel O(1)。target ABI/RAM・CPU時間未計測。
- 10Hz正常時はopen/close/consume各1、begin/ready/finish各2で90 owner同期/s。100〜500cycle/同期仮定、2×240MHzで0.001875〜0.009375%（lock待ち/時計/プール/画像処理除外）。最大4開始/窓なので6ms/画像演算仮定では2→4処理の追加12ms/窓、dual-core 6ポイント増、同frame片側のみなら3ポイント増。実測ではない。実際の期限予算内でのみ再試行する。
- 新規コードblob（ローカル実行済み）: header de9e755c387154e4a5ef4dd75f5e31a13eca2067, host f72c29d29f72b300b3c89ba109a4715d72067138, pool 2d0ec708a70d22082fae7b2d2cfaa38f42b10cb4。

## 次
低FPS時の未消費frame再利用と新規観測頻度の分離、#216予約/#217carry/#207 telemetryとの統合。CI・Xtensa・自由競合・実機精度・負荷は未確認。基本方針と本番firmwareは変更しない。
