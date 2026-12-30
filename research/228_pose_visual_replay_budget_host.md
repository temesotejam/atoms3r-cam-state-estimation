# 228: 実gyro履歴で再伝播の区間数・予算・候補確定を検査
2026-12-31 JST / 開始main d26f2c9a5642a1069620024682da963e759c08f7

## 問い
#227の均一周期算術モデルを実CloneGyroHistoryの区間検査へ接続し、履歴不足・断絶・旧epoch・backlog・実費超過・途中失敗時にliveを変更しないか確認する。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引の関連項目、#227/#135/#157/#179、実温度/非温度historyを確認。今回は非温度の既存履歴を変更せず、テスト内に単一ownerの独立候補を置く。

## 実装と制約
- backlogが非ゼロなら即時に視覚処理を見送る。空の判定は呼出し元から渡す合成snapshotであり実queueの排他保証ではない。
- 鮮度とcutoff（呼出し元でIMU guard/観測期限の小さい方に設定する想定）の残時間を確認。count用advanceの最悪費用をscanBoundとして事前予約。latestTimeは実標本時刻でwall clockと区別。
- 既存advanceにcount-only callbackを渡し、正確な部分区間数とgapを調べる。count後の時計で再検査し、fixedBound + n*stepBound が残時間内の場合のみ候補を計算。fixedBoundには再走査・時計・確定処理の上限を含める必要がある。乗算overflow回避のため除算で比較。
- replayのcallbackはローカルdoubleのみ変更。途中失敗・時計逆行・完了期限超過で破棄し、成功のみliveを更新。姿勢補正そのものやwatermark、実時計、owner停止・epoch再検査・次tick延期はまだ接続していない。テスト内では時刻加算がoverflowしない範囲を使用。
- 現状のadvanceは内部で2走査するため、countとreplayで最大4走査（16標本なら60区間訪問）になる。#227の費用モデルにcountを無償で足してはいけない。専用count/preflight APIで1走査を削減する候補は次回比較。実温度historyの品質検査を省略しないこと。

## ホスト実行結果
Debian x86-64 g++ 14.2.0、C++11。取得したinclude/clone_gyro_history.hppをローカルに転記しblob cfaa07070c1a7eaca8fa969a060c884228782940 と一致を確認。
テストblob 6ae9fb168d6697abeb2ee65329e81b584cfda87b。
- g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/pose_visual_replay_budget_host.cpp -o /tmp/replay228test && /tmp/replay228test
- g++ -std=c++11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/pose_visual_replay_budget_host.cpp -o /tmp/replay228san && /tmp/replay228san
両方PASS。20標本投入（16保持、4上書き）、5ms間隔、capture=41500us→最新96000usの11部分/完全区間、x方向一定1rad/s。10要因の直積2048条件。期待分類の算術参照と照合。
| 分類 | 件数 |
|---|---:|
| 採用 | 6 |
| backlog | 1024 |
| 履歴・epoch・gap | 136 |
| 予算不足 | 72 |
| 鮮度・期限超過 | 786 |
| 時計逆行 | 16 |
| 途中step失敗 | 8 |
全2042拒否条件でlive不変、6採用で0.0545radのスカラー積分を加えた値が解析値との差1e-10未満。異常を多くした試験であり実機の採用率ではない。初回ローカル転記でlatestTimeの2行を1行にしていたためblob不一致、原文に合わせて再試験し一致確認。物理IMU/実時計/本番姿勢kernelは未使用。

## 資源・トレードオフ
既存履歴sizeof=400B（PC実測）、永続追加RAM/画像バッファ0B、テスト内の候補double 8B（実姿勢・共分散の一時状態は別）。最大4*15=60区間訪問、最大15 replay step、O(N)。仮に1区間訪問100 cycles、10Hzで常時最大長なら60,000 cycles/s、240MHz dual-core全体0.0125%（再伝播kernel・OS・時計除外）。実測ではない。仮定preflight 100us、replay固定100us＋各100usなら最大1700us、200Hz周期5msの34%、400Hz周期2.5msの68%、1000Hz周期1msに入らない。10Hz常時なら2core全体0.85%（同じ仮定）。平均占有率だけでは周期達成を判定できない。見積過小時の完了棄却はlive破壊を防ぐがIMU周期超過は取り消せない。backlog非ゼロで一律棄却すると連続到着時に視覚が飢餓する可能性あり。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-31確認、公称240MHz dual core、GC0308最大30fps）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （us時計、deep sleep後ゼロ）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d26f2c9a5642a1069620024682da963e759c08f7/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d26f2c9a5642a1069620024682da963e759c08f7/research/227_pose_visual_replay_admission.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d26f2c9a5642a1069620024682da963e759c08f7/research/135_clone_imu_ingress_cpp.md

## 次
区間countの1走査APIと実温度履歴を比較し、各段階の実測時間・backlog変化・最小視覚観測頻度・延期取消を評価。ownerの実姿勢候補/epoch/適用済みwatermarkと結合。今回のテストはCI未登録、前回mainのpush CI検索は0件（成功とは判定しない）。基本方針・本番を変更しない。実機精度、CPU負荷、RTOS動作、実時計、WCETは未検証。
