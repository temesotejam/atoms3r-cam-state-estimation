# 123: owner停止時の視覚補正棄却とACK drain
2026-12-26 JST。開始main 5bd03dc209a5580f76a70ee1f7e80447b041e6a6。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、122、owner transaction/transport/mailbox、capture dispatch、lifecycle、stop drain、既存host回帰を確認。122 CI 24/24 success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51820407084 （owner-queue-smoke build含む。実機動作ではない）。

## 問いと監査
従来のCloneStopDrainは新規dispatchとworker終了許可を管理するが、既存transactionのpollは停止要求を知らない。壁期限内のACKはseed/pairとして採用され得る。停止は壁期限超過・epoch resetと別のイベントであり、停止後にIMU姿勢へ遅着視覚補正を入れない契約が必要。停止以前にownerが完了した補正は取り消さない。

## 変更
単一ownerがstopVisualを一度呼ぶ（外部停止要求はownerイベントとして直列化）。owner-only latch、transport abandonでpending→draining（キー保持、時計/epoch不変）、論理cloneとactive snapshotをdiscard。現在q/biasと6x6 marginal、revision・時刻は保持。ACK送信失敗、clock regressionでもqueueを消さず、matching ACKだけでidleに戻る。dispatch/resetを停止後拒否。capture dispatchは停止時busyを返しgyro catch-upを行わない。IMU-only伝播は別owner loopが継続する契約。mailboxのpublic低水準APIの直接操作でこの契約を迂回してはならない。stop latchは一寿命のみ、再開には独立した退役確認と再生成が必要。CloneStopDrain/publisher guardとの統合、queue_faultの隔離は今後。ACK回収だけではworker終了を証明しない。

## 検証
- JS合成スケジュール: seed/pair、worker receive前/後/ACK公開後、送信失敗0/1/2/4/100、期限内外、時計逆行有無（公開済みACKに失敗は矛盾なので除外）、88条件。停止後の視覚採用/参照昇格を許す基準モデルは44条件で禁止イベントが発生、abandonモデルは0。基準はACKが完全かつ通常の融合採用条件を満たす仮定。JSはC++実行ではない。
- 既存C++ transaction host回帰に24条件（空、seed pending、reference retained、pair pending×3 stage×2 receipt age；空/retainedのstage/ageは反復対照）追加。送信失敗、逆行時ACK保持、drain、停止後再dispatch/reset拒否、現在q/bias・6x6 marginal不変、inactive zero、時刻継続を検査する。既存CIのhost対象を利用。新C++試験は未実行。
- container Git DNS失敗、connectorで原文確認。実機未接続。

## 資源評価（設計/仮定）
owner bool 1B＋alignment（sizeof未測定）、新規画像・キュー・タスク・動的確保なし。停止時clearInactiveは12x12=144条件判定、108 zero store（432B）、active snapshot初期化、論理metadata reset。6x6 covarianceコピー不要。通常dispatchに1 latch check（capture経由は2）、30Hz・1 check 100cycles仮定で6000 cycles/s、240MHz×2全体0.00125%（OS/メモリ待ち除外）。停止後の視覚補正起因の姿勢変化は契約上0、IMUドリフト/実画像精度は未評価。無期限ACK障害では資源隔離継続、停止時間の上限保証なし。

## 一次資料
- ESP-IDF v4.4 ESP32-S3 FreeRTOS queue peek/receive、コピーと寿命: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html
- M5Stack公式（240MHz×2、GC0308最大30fps）: https://docs.m5stack.com/en/core/AtomS3R-CAM
上流commit未固定、外部コードコピーなし。既存方針・PlatformIO設定・本番loop変更なし。

## 次
新CI確認、停止順序（publisher close・owner stopVisual・ACK drain・worker permit・最終handoff）とfault隔離の一体診断、実owner loop/高周期姿勢予測、長時間3D評価。実機で周期・CPU・RAM・精度・他アプリ余力を測定する。
