# 177: 実完了時計での鮮度再検査とduplicate preflight

2026-12-28 JST。開始main 2fe01901fb6e4ddc95eb0005e4c6447dbfed2876。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、176報告、実snapshot/live/retained pose/slot/latch/quality latchを確認。基本方針・本番firmware・既存C++・CIは変更しない。

## 問い・実コード監査
176の buildAndPublishRetainedThermalPose は同一 now を replay前の鮮度検査、snapshot.builtUs、publishの鮮度検査に使う。実時刻を前取りした場合、replayが期限をまたいでもstoredを返し得る（後続readでは正しいnowなら拒否されるため、そのことだけで不正制御入力が出るとは限らない）。また buildAndPublish はticket一致だけを事前検査し、open/consumedは重いbuilder後のpublishで判定。duplicateはpayloadを書き換えないがreplayを浪費する。#168の独立coalescingではなく、#176の同期single-owner経路が今回の対象。

## 提案契約（未実装）
1. exact latchに副作用のない canPublish(ticket) = open && match(ticket) && !consumed を追加し、slot経由で信頼ownerのみ使用。品質/axis不良を単にpreflight拒否して現在の失敗barrierを飛ばさない。
2. preflight成功時に単調時計beginを読み、既存builderへ渡す。候補のsample/observed時刻は変えない。
3. builder直後に同じ時計endを読む。end < begin、独立gyro/thermal期限超過、builder失敗は現在ticketの失敗としてconsumeし保持を無効化する。成功ならcandidate.builtUsをendとしpublish(ticket,&candidate,end)。閉鎖・旧ticket・duplicateはbuilderも時計読取も行わず、既存barrierを変えない。
4. 現在のsingle-owner、非再入、同じhistory/anchor/residual provenance前提を維持。コア間ロック内でreplayしない。endはbuilder終了後の観測値であり公開線形化時刻ではない。commit直前・読取時再検査と計測オーバーヘッドの境界を今後評価する。時計の異常は運用上別途faultとして記録し、deep sleep後は旧producer隔離と世代再初期化が必要。

反例: sample=10000us、observed=9000us、begin=10500us、end=13100us、gyro期限5000us、温度期限3000us。beginで両方freshだがendで温度age4100usとなる。sampleやobservedをendに置き換えるのは誤り。

## 合成モデル
tests/clone_thermal_completion_clock_model.js をV8で実行（Node CLI未実行）。開始age 0/500/2000/2500us、処理時間 -1/0/100/500/1500/2600/5000us、gyro/温度期限2500/5000/10000us、温度lag0/1000/2000us、current/duplicate/old/closed、builder正常/失敗、後続duplicate有無の直積。12,096条件・72,576 assertions PASS。
- 旧方式stored 1344、うち完了時刻基準で不適合586（時計逆行も含む）。提案stored 758、不適合0。
- builder呼出 10,584 → 3,024。duplicate 4,536、closed 3,024呼出を省略。
- current時計逆行432/432でinvalidated。旧/duplicate/closedは新しい失敗をconsumeしない。
数値は意図的に異常を多く含む決定論的モデル。実機発生率/精度ではない。閉鎖状態でのretainedフラグは「今回の呼出が既存フラグを変更しない」ことの抽象fixtureで、実closed latchが読めることを示さない。uint64境界、並行処理、実C++、CPU実測は未検証。

## 資源と精度
追加永続RAM 0 Bを目標（既存ticket/builtUs/consumed利用）。一時時計値2個で論理16 B、stack/ABI未計測、画像追加0B、動的確保なし。preflight/期限検査はO(1)、現builderは最大16標本のO(N) replay。2時計読取と追加検査計300cyclesと仮定、400Hzなら120,000cycles/s、240MHz片core0.05%、2core合計0.025%。実cycleではない。duplicate 40回/sを各2.6msのCPU占有replayと仮定すると省略で104ms/s（片core10.4%、全体5.2%）削減可能、実発生頻度・実CPU占有は不明。期限再検査は角度推定式を変えないが不適合データを棄却するため、可用性は低下し得る。角度精度は今回評価しない。

## 一次資料（2026-12-28確認）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （起動後us単位、deep sleep後ゼロ）
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html （現行APIの時計仕様、対象固定SDKでの実cycle保証ではない）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2fe01901fb6e4ddc95eb0005e4c6447dbfed2876/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/2fe01901fb6e4ddc95eb0005e4c6447dbfed2876/include/clone_thermal_retained_pose.hpp

次: clock注入C++ adapterと副作用なしpreflight、既存176回帰保持、実時計期限境界、owner寿命nonce、161回帰、独立coalescing、実RTOS/ESP32/CI/実機。実機未接続。
