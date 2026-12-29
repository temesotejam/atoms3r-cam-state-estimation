# 204 期限・論理認可・観測鮮度の分離と窓報告の再設計
2026-12-30 JST / 開始main 4d31aaa3abae200294591d7d942fd576009363b4

## 問いと現状
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#195/#202/#203、旧feedback header/test、実診断worker、platformio/CIを確認。#203のpush runは取得できなかった（未確認）。旧src/pose_use_cross_core.cppのlateはok=trueのときだけ増えるため、論理棄却した処理が実deadlineを超過してもlateに現れない。任意画像処理の負荷制御には全claimed slotについてfinish<=deadlineを独立に記録する必要がある。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html — callback dispatch遅延、共通us時計、skip_unhandled_events。
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html — 固定core、タスクAPI。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4d31aaa3abae200294591d7d942fd576009363b4/include/pose_window_feedback.hpp — 旧単一bit基準。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4d31aaa3abae200294591d7d942fd576009363b4/src/pose_use_cross_core.cpp — ok/finish/deadlineの現状。
外部コード転用なし。

## 提案（整数モデル、実装前）
各workerは単一writer、100ms窓、producer40/consumer100予定slot、共通epoch、5秒50窓の有限run。2個の32bit atomic候補に同じ11bitの非再利用窓ID+1を付け、下位21bitは7bit×3 count。timing wordはclaimed/onTime/reserved0、quality wordはusable/ageKnown/fresh。missing=予定-claimed、late=claimed-onTime（論理成否と無関係）、timelyReject=onTime-usable、unknownAge=usable-ageKnown、stale=ageKnown-fresh。usableは期限内に論理認可まで成功した数。lateと論理棄却の交差内訳はこの表現では保存しない。鮮度はusableについてのみ、実観測時刻と閾値が取得できた場合に判定し、未取得はunknown。閾値は用途別で暫定。現在の診断に実観測はないので実値として報告不可。
最終予定slotを記録した時だけ両wordを公開。最終slot欠落は報告なし。時刻に対して厳密に前窓のIDのみ受理、欠落・異ID・範囲不正はunknown。timingが完全かつ欠落/late=0なら任意画像処理の時間側feedbackをhealthyにできるが、姿勢品質の保証ではない。qualityが異ID/不整合ならunknownとして扱う。個々のwordに全payloadを格納、同一窓内不変、古い値を再利用しない。quality→timingのstoreを仮定するが可視順序には依存しない。実C++ memory model・atomic lock-free・WCETは未確認。時刻再検査をchunk直前に行い、品質不足は別のdegraded通知と必須視覚観測契約で処理する。任意処理を許す条件が揃っても必須処理の予約・lease期限・残時間の別ゲートを省略しない。
11bit IDにより最大2047窓=204.7秒の有限run。長時間運用には停止/退役を保証したepoch切替または別の表現が必要（wrap禁止）。7bitは最大127予定slot/窓。既存#203を残す。

## 合成検証
tests/pose_window_split_model.js の同一run関数をV8実行。1512条件（6状態×3/4枠の全列挙、欠落/遅延/期限内棄却/鮮度unknown/stale/fresh）、48個の窓ID混合、最大bit値・不正count・末尾欠落・回復・重複・範囲外を検査、assert全通過。実並行実行やC++メモリモデルの検証ではない。
#195と同じ理想2500us publish周期、1000us利用周期、capture→commit 100us、2500位相×100枠=250000枠を再現。全処理がdeadline内完了する合成仮定、publish同時刻はpublish先行。鮮度閾値1500usを例示（capture age+100us、真値/実計測なし）。
| 指標 | 結果 |
|---|---:|
| 正当な論理棄却 | 10000/250000 (4%) |
| 旧全成功ゲートが不健全な固定位相 | 500/2500 (20%) |
| 新timingゲートが不健全な固定位相 | 0/2500 |
| 閾値内の期限内認可 | 140100/250000 |
遅延した論理棄却を1件注入した窓は新timingゲートで不許可。画像処理を許せる位相は増えるが、姿勢結果の認可率や精度は改善していない。画像負荷と期限違反の因果推定も未実施。

## 資源・次
各workerにatomic word×2、局所nextと5countを全てuint32_tと仮定: 32B/worker、計64B（旧PC24Bから+40B相当、ABI未計測）。追加画像0B、heap不要、O(1)、1400 record/s、最大40 store/sと10Hz判断で40 load/s。各record/store/load 50〜200cycles仮定では74000〜296000cycles/s、2×240MHzの0.0154〜0.0617%。実CPU・時刻取得・chunk毎判断・メモリ競合は別。実C++/Node実行/CI/ESP32/実機/姿勢精度未検証。次はC++11型と並行試験、target lock-freeと逆アセンブル、既存比較を残すtelemetry-only診断接続、最低視覚観測頻度と長時間epoch契約。基本方針・本番・既存診断を変更しない。
