# 224 低FPS時の未消費frame再試行と新規観測の分離
2026-12-30 JST / 開始main c22537da21f94bed1791231c40f8fa0398644389

## 問いと確認
#223ではopenのseq<=seq_拒否により、前窓で未適用のframeも新窓で再試行できない。低FPSで観測機会を回復しつつ重複融合・過負荷を防げるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#223、実header、#216/#217を確認。#223 push CI run 52729282323 completed/success、取得30 jobs全success（host含む）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c22537da21f94bed1791231c40f8fa0398644389/include/pose_visual_window_request.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52729282323
- https://docs.m5stack.com/en/core/AtomS3R-CAM — 公称ハードウェア。実効FPS未確認。
- https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h — frame timestampは最初のDMA bufferのboot相対時刻。現行master参照で固定SDK・露光代表時刻とは未照合。
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html — deep sleepで原点がリセット。clock domainの確認が必要。外部コード取り込みなし。

## 候補契約
最新frameのみを対象とし、前窓から持ち越すのは画像の所有権や古いticketではなく、frame identityと失敗理由・試行残数。新窓で新ticket、exact leaseの再取得、hard認可/期限/鮮度の再検査を行う。前窓のworker drainが必要。画像が残らない場合は新frameに移行。最新frameが未適用かつ一時的失敗と明確に判定できた場合のみ再試行。品質不合格（不変な入力への決定的拒否を仮定）と結果適用の成否不明は再実行しない。hard vetoは必ず維持し、後窓で独立認可が復帰したときのみ再評価。
同一frameのchannel開始上限2は窓をまたいで共有する案（今回のモデルは窓内再試行なし・1ペア/窓のため2ペア上限）。#223の窓内上限を別枠として加算してはいけない。既知の未適用を再試行する場合も新しい観測の採用は1回まで。結果metadataのconsumeと姿勢ownerの補正適用は別であり、実際の効果を確定できる線形化境界に適用済みwatermarkを置く必要がある。曖昧ACKは隔離し成功と計上しない。新しいframe採用後の旧frame再試行禁止、時計/校正/owner変更はdrainとepoch再構築、旧適用済みIDの再認可禁止。新規観測頻度は一意に適用確定したframeで数え、capture stampで鮮度を計算、過去観測に基づくIMU予測は別指標。絶対Yaw/姿勢精度は保証しない。

## 合成実験
tests/pose_visual_low_fps_retry_model.js（commit f77b4f023b0a88dd979f7aef7e958adf38cd0d37、blob 96f61555ada17affe0e84af752dae9ecc143896e）をV8で実行。100窓/10秒、100ms枠、20ms開始、12ms/ペア、5ms publish遅延。整数us、frame周期33.333/100/150/250/500ms、位相0/10/30/60/90ms、age上限80/150/300ms、5シナリオ、3方式で375条件/1125 runs/112500窓試行。strict=前要求seqより新しいもののみ、blind=同一frameを毎窓再処理（危険な対照）、bounded=最新frame・適用済み除外・terminal除外・最大2ペア。transientは各frameの初回のみ失敗、qualityは毎回決定的失敗、hardは各frameの初回要求時のみveto（演算なし）、ambiguousは初回の効果発生後ACK消失。ambiguousは真の効果ありと仮定した反例、確定成功に含めず鮮度も更新しない。画像常に最新のみ取得可能と仮定。実画像/lease/RTOS/姿勢融合/overrunなし。#223全機能を模したものではなくopen制約の比較。全条件assert PASS（bounded重複0、各frame最大2ペア、決定的失敗1回、ambiguous成功0、strict以上の確定採用、clean同等、blind以下の演算）。
代表: 4fps（250ms周期）、位相0、鮮度上限300ms。各セルは確定採用/ペア演算/重複効果（ambiguousでは未確認の初回効果後の再適用を含む）。
|条件|strict|blind|bounded|
|---|---:|---:|---:|
|clean|40/40/0|100/100/60|40/40/0|
|transient|0/40/0|60/100/20|40/80/0|
|quality|0/40/0|0/100/0|0/40/0|
|hard|0/0/0|60/60/20|40/40/0|
|ambiguous|0/40/0|60/100/60|0/40/0|
transient boundedの確定採用4Hz、最大採用間隔300ms、最大capture→採用182ms、capture基準の鮮度有効時間56.7%。cleanは93.28%、最大gap300ms、最大age82ms。300msは感度評価の仮定で安全閾値ではない。10Hz要求を4fpsで満たせない。blindのclean見かけ10Hzは重複を含む。全条件の合計: strict 18400演算/4600確定採用/重複0、blind 22970/8256/2184、bounded 19872/6072/0。boundedの回復1472件。集計は現実の確率・精度を示さない。

## 資源・採用
12ms/ペアが純CPU時間という仮定では4fps clean boundedは48ms/s、2×240MHz全体2.4%。blind 120ms/s=6%、3.6ポイント差。transient bounded 96ms/s=4.8%（strict 2.4%で採用0）。2ペア/frame制限は実行時間上限ではない。実機時間は未測定。追加状態案: uint64 lastAppliedSeq, lastAppliedStamp, currentSeq, currentStamp、uint32 epoch、uint8 attempts[2], terminal, reason =40B理論（既存状態との重複削減・ABI・同期別、画像追加0B）。判定O(1)、追跡処理は別。freshness telemetryと予算管理は観測採用の真実を共有し、再試行上限は成功/失敗にかかわらず開始時に予約。予算超過なら劣化通知、強制解放なし。

## 次・未検証
C++11候補では#223を残し、適用ownerとwatermark、窓をまたぐchannel試行残数、明示的な失敗理由、曖昧ACKの隔離を実poolと回帰。#216予約/#217carry/#207 telemetryへの接続。Node単体/新CI/実RTOS/実機CPU/RAM/精度未検証。今回JSのみ、本番firmwareと基本方針不変。
