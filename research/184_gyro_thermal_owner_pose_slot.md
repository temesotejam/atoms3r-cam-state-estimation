# 184: 旧ownerの完了・gap通知による現行保持姿勢の汚染防止

2026-12-29 JST。開始main 5362c02e5eae03a11b7718d9abf0ee452a697303。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#183、実owner lifetime・retained pose/slot/latch・snapshot・履歴/外挿ソースを確認。今回は #183 の次課題から、旧成功/失敗完了と独立gap通知の前置照合を優先。既存header、本番、CI、基本方針は無変更。

## 問い・設計
再構築前後でepoch/revision/generation/sampleUsが一致すると、裸の旧成功は新slotへ格納され、旧失敗は現行ticketを消費、独立gapは現行軸の認可を破壊し得る。実OwnerLifetimeEnvelope::dispatchでslotの変更前に所有者を照合する。完了・gapは別通知だが、いずれも発行元に固定されたhandleを使う。受信側で旧payloadを現行handleへ再stampしない。現行gapは従来どおり失効させる。旧成功を隔離しても、同一ownerの古いticket/期限・予算・軸の検査を省略しない。

読み出したコピーは元ownerのhandleでstampし、受信側が照合する。ただし同一owner内の期限切れやgap後にもコピーのIDは一致するため、IDだけで使用を認可できない。利用時の鮮度と現行認可を別に確認し、actuator commit/退役/別bootは別契約。外部排他が必要で、寿命ID単体は同期ではない。ESP-IDFのSMP資料は短いspinlock区間を求める。固定長コピー/状態照合のみを排他範囲候補とし、履歴積分や任意callbackの全体をspinlock下に入れない。

## PCホスト回帰
tests/clone_thermal_owner_pose_slot_host.cpp、blob ea5b6bdb7f615fcd25cf1c7c190d86f6a08f647e。
実4 headerをconnectorから転記し git hash-object で一致確認:
- owner_lifetime 64758c50c9bbcb13a99a7cb290474f44c2673047
- quality_latch 7aee4aa9ae99c42e049f96739a58dd393dc195ba
- retained_latch 13e0da49280e6080f0675e53907b6dcaefe0af26
- retained_slot 23ad947716cfa3c48af644ca28069ca8852ade6b

g++ Debian 14.2.0-19、-std=c++11 -O2 -Wall -Wextra -Werror -pedantic -DASE_POSE_SLOT_FIXTURE -Iinclude、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie の両方PASS。実slot/latch/envelopeを使用するがsnapshotは同フィールド形状のfixture、生成値は合成、実builder/予測関数は実行しない。既定（fixture macroなし）では実snapshot headerを読むコードだが、そのビルドと181 real modeは未実施。

3時刻×3期限×3旧event×2保持状態×4完了遅延×2反復数=432条件。裸の旧eventは各条件1回、432/432で誤受理（成功/失敗/gap各144）。guardedでは旧完了576回・旧gap288回を全棄却、callbackゼロ。事前保持あり216条件では旧通知直後の保持rateを維持、なし216条件では出力変更なし。現行完了288保存/144期限超過失効、保存時のコピーID不一致288回を棄却。現行gap全432条件で失効。これは意図的なticket衝突の合成試験であり発生率ではない。生存期間内の正しいhandle発行、単一owner直列処理を前提とする。

## 資源（PC sizeof / 理論試算）
snapshot 96→envelope104 B、completion fixture104→112 B、slot144 B（既存slot無変更）、永続追加は採用する保持envelopeごと8B、handle 8B、画像バッファ0。固定長ID照合O(1)、追加浮動小数点演算0。400Hz完了＋1kHz読取それぞれ照合1回、100cycle/照合と仮定: 140000cycle/s、240MHz片core 0.0583%、dual-core全体0.0292%。snapshot copyの追加8B×1400=11200B/s（1回/イベントの仮定）、コピー本体/lock待ち/OS別。1回100cycleは実測でも上限でもない。旧成功を誤受理すれば合成rate 9対現行3 rad/s、実角度誤差は未評価。姿勢精度・CPU時間・実効周期は実機で未測定。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （SMPの排他と短いcritical section、2026-12-29確認。固定SDKの実装と照合は未実施）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/5362c02e5eae03a11b7718d9abf0ee452a697303/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/5362c02e5eae03a11b7718d9abf0ee452a697303/include/clone_thermal_owner_lifetime.hpp
外部コードの転載なし。

## 次
181 real modeと本試験の実snapshot型ビルド、実prediction copyの使用時認可/失効競合、183のpark証明・キュー退役、161回帰、実nominal/CI/ESP32-S3ビルド・実機測定。ローカルGitはDNS失敗、connectorで代替。今回は実装変更でなく接続契約を試験した。
