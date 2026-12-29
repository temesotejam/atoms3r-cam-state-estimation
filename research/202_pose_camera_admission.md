# 202 画像処理の期限内admissionと遅延feedbackによる負荷制御
2026-12-29 JST / parent c770a7f8afcb59ea0d1c9b947615bb6a3632d90d

## 問い・確認
#201独立scan taskから、画像処理を小さな独立単位で止められる場合、固定負荷より姿勢期限と画像処理機会を両立できるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#201、pose_camera_load.hpp、dispatch modelを確認。#201 CI run 52519664622 completed success、取得した30 jobs全success（API first pageのみ、総数未断定）。https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52519664622

## 原典
- https://docs.m5stack.com/ja/core/AtomS3R-CAM — 2x240MHz、8MB PSRAM、GC0308最大30fps。
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-guides/performance/speed.html — task priority/yield。優先度だけでは共有メモリ競合・割込遅延を保証しない。
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html — 高分解能時計、callback dispatch遅延。壁時計とCPU消費を区別。
- 固定版API参照 https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html
外部コード取り込みなし。

## 設計仮説
100ms画像枠を最大4独立chunk（例:異なるROI群）に分け、開始前に現在時刻+見積4000us+余裕1000usが枠終端より厳密に小さいときのみ開始。開始済みchunkの強制中断なし。前枠の姿勢周期欠落・期限違反を1件でも観測した場合、次枠の任意chunk上限を0にする。健全窓5連続で上限を1戻す（最大4）。欠測telemetryも次枠0。窓ID・鮮度・一貫したsnapshot必須。現在の診断は終了後の集計のみなので周期中の安全な集約経路が必要。推定に必須な観測と他アプリ任意処理は別契約とし、観測欠落時は品質低下を明示する。imageProbeScanの部分和を全画像統計として使用しない。

## 合成モデル
tests/pose_camera_admission_model.js の同一関数をV8で実行。100025検査/条件PASS（100001整数境界、18方策条件、6追加assert）。200窓/20秒、100 pose tick/窓、1tick基準100us、通常chunk4000us、通常開始20ms。50〜99窓だけ条件変更。contention: chunkごとに異なる1 tickへ1200us共有stallを仮定、external: 独立2 miss/窓、late: 90ms開始、overrun: 実chunk30000us（見積据置）、missing: 50〜59窓のtelemetry欠測。通常stall100us。スケジューラ・割込・RTOS・DMAを再現しない。固定方策は期限前の追加admissionなし、枠をまたいだchunk後は当該枠の追加停止。overrunの次窓への繰越なし。最初のoverrun fixtureは18000usだと4chunkでも92msに収まるためassert失敗、30000usに修正（意図した反例を作るため）。

各セル: 完了chunk数（期限外含む）/合成姿勢miss数/期限外chunkのある窓数。各方式最大800chunk。
| 条件 | 固定4 | 固定2 | adaptive |
|---|---:|---:|---:|
| clean | 800/0/0 | 400/0/0 | 800/0/0 |
| contention | 800/200/0 | 400/100/0 | 566/12/0 |
| external | 800/100/0 | 400/100/0 | 554/100/0 |
| late | 750/0/50 | 400/0/0 | 700/0/0 |
| overrun | 750/0/50 | 400/0/0 | 611/0/4 |
| missing | 800/0/0 | 400/0/0 | 714/0/0 |

contention初回miss/減量判断は窓50/50（効果は次窓）。外乱単独では画像を減らしてもmissが減らない。overrunでは見積超過で期限違反が残る。最悪実行時間保証ではない。欠測開始後の1窓遅れも残る。chunk数は処理機会の代理であり視覚補正精度ではない。

## 資源
上限4/2/0 chunk、各4000usをCPU占有と仮定すれば10Hzで2コア全体8/4/0%。1chunk=4800画素の単純走査と仮定し最大192000画素/s、追加画像payload 0B（既存lease）。上限/健全連続数/窓ID/flags等4xuint32_t=16Bの設計概算、実同期・集計・alignment別。1窓1回O(1)更新+最大4admission/窓、各100〜500cycles仮定なら最大50回/sで2コア全体0.00104〜0.00521%。時刻取得・同期・メモリstall除外。

## 未検証・次
モデルのみ。保存JSのNode.js実行、C++、CI登録、ESP32、実機、実精度未検証。次は完了窓ID付き姿勢telemetryの非ブロッキング取得、chunk境界・lease解放・有効な部分観測、最低観測頻度と劣化通知を設計。既存mode0〜4、本番・基本方針不変。
