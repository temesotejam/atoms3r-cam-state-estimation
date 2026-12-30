# 217 視覚処理leaseの解放境界とoverrun繰越
2026-12-30 JST / 開始main a12809fb72e62a576efb6d1b0e1dd1d52840bf70

## 問い・確認
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引末尾、#201/#202/#216、実mainのlocked_camera_pool.hpp、shared_camera_pool.hpp、pose_camera_load.hppを確認。#216のpush workflow照会は空（CI成否不明）。#216では独立窓のため実行時間超過が翌窓へ影響しなかった。今回は時刻を単調に進める単一workerモデルで、実lease APIを置換せず、まとめ保持とchunk毎exact再取得を比較する。C++実装に先立つ契約の選択。

## 原典
- https://docs.m5stack.com/ja/core/AtomS3R-CAM — 2x240MHz、8MB PSRAM、GC0308最大30fps（公称）。
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html — 64bit us時計、deep sleep時の原点変更、遅延callback。
- https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h — fb_get/returnと最初のDMA buffer timestamp。現行masterを参照、固定SDKの同等性・露光時刻は未確認。
- https://github.com/espressif/esp32-camera/blob/master/README.md — PSRAM帯域・非JPEG/カメラbuffer運用上の注意。実効FPSは要測定。
- 実pool: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a12809fb72e62a576efb6d1b0e1dd1d52840bf70/include/locked_camera_pool.hpp と同コミットのshared_camera_pool.hpp。read/readExactはcallback終了後RAII解放。exactはbest effortで別画像に置換しない。producerはlatestとreader保持slotを除外。callback中のpointer外部保持・強制task削除は禁止。外部コード取り込みなし。

## 設計とモデル
tests/pose_visual_lease_carry_model.js（commit 5ccc08d420fc2646d56ad896a987c57a37aaa2ff、blob 87ffe3a98b57cbddbd2f6433bb4a89de9a854e06）をmainから再取得し、同じ関数をV8で実行。6シナリオ×2 pool容量×2 publish周期×2 lease方策×3 dispatch gap×3 release時間=432条件、43200窓。単一worker、整数us、100窓/10秒、100ms枠、開始位相20ms、必須12ms/任意8ms最大4、鮮度150ms、余裕1ms（仮定）。publish周期33.333/100ms、capture=publish-5ms（起点0にclip）、コピー・publishは瞬時、他アプリreaderは初回画像を試験終了まで保持する強いストレス条件。writerはlowest free indexを選ぶ。実poolの同時writer予約時間・別々のlease ID・lock・RTOS・DMA・実画像を再現しない。clock domain固定、全画像品質合格、soft/hard認可は停止以外常時許可。ticket失効はin-flight作業認可の世代変更（校正epochではない）。値は確定仕様ではない。

各窓で必須観測は最新画像のlease中だけ計算、解放後に実時計・停止・ticket・鮮度を再検査して採用。任意chunkは同一frameをexact取得。batchは1回のleaseでまとめて処理し解放後に一括公開、chunkは各解放後に個別公開（同一画像の全結果が必要なアプリでは部分公開を全結果とみなさない）。dispatch gapを待っても次chunkに間に合わない場合は待つ前に終了。強制解放せず、期限超過・停止中もcallbackが戻るまでleaseを保護。期限を過ぎた窓は再実行しない。release中のpayload identity、全lease取得/解放数一致、採用時刻・frameの単調性、鮮度、停止後非採用、4slot publish dropなし、反例の存在をassert。停止/認可変更と結果公開はモデルでは逐次化されており、実C++では線形化点の同期が別途必要。処理時間見積にはreleaseを含めず意図的に反例を作った。

## 結果（合成、実機測定ではない）
代表条件は4slot/33.333ms publish/200us release、100窓。gap以外は0ms gap。edgeのみ2000us release。
|条件|必須採用|任意公開|worker最大lease時間|worker lease数|exact失敗|
|---|---:|---:|---:|---:|---:|
|正常 batch|100|400|32.2ms|200|0|
|正常 chunk|100|400|12.2ms|500|0|
|15ms gap batch|100|300|54.2ms|200|0|
|15ms gap chunk|100|201|12.2ms|301|99|
|190ms必須overrun chunk|90|360|190.2ms|455|0|
|release-edge chunk|90|360|81.75ms|460|0|

190ms実行を窓30〜39に設定すると実行95、期限超過5、完全欠落5、採用90。#216の独立窓の超過10件とは分類が変わる（条件も異なるため直接の性能比較ではない）。edgeでは20ms開始+79.75ms演算=99.75msに演算終了するが2ms解放後は101.75ms、10件すべて解放後期限超過。停止中必須1件を棄却、停止中任意はbatch120件/chunk122件公開で終了（停止前の確定分のみ）、ticket失効1件棄却。全条件でworker lease解放数一致。4slotでは全216条件でpool publish drop 0。3slotの最悪条件release-edge/3/33333/batch/0/2000で300 publish attempt中ではなく191成功+109拒否=300件（時間範囲は最後の処理終了まで）。これは他アプリが1slotを保持し続ける合成条件であり実機発生率ではない。最悪exact失敗99件/100窓。4slotでもexact再取得は保証されない。初期版はbatchが使えないdispatch gapを待ち期限を越える欠陥があり、gap前のbudget検査を追加し再実行した。独立窓の時刻逆行referenceは削除。

## 資源と採用判断
3→4slotの追加payload=160×120×1=19200B=18.75KiB PSRAM、既存4slot=76800B=75KiB、metadata/alignment/DMA別。latest+最大2readerで最大3slot除外のため、1writerの予約開始時に4slotあれば少なくとも1slot候補（serial枯渇・lock異常等除く）。3slotは全て別slotを保持すると候補なし。既存4slotを維持し追加画像payloadなし。正常chunkはbatch比300回/10秒=30 lease/s増、取得・解放で60 lock/unlock対/s増。1対100〜500cycle仮定なら2×240MHz合計0.00125〜0.00625%増（lock待ち/探索/時計等除外）。exact探索O(S)、S=4固定で有界。最大保持32.2→12.2msは通常fixtureの62.1%減だがoverrun時190.2msの反例。期限を満たせないworkerを強制解放して他taskに上書きさせてはいけない。chunkの途中失敗を許容できる独立処理は短leaseを優先候補、同一frameの全chunkが必須なら短いbatchまたは小さな特徴量コピーを比較する。PSRAM追加だけで実FPSや精度は保証しない。

## 次・未検証
C++候補は実LockedCameraPool callbackで結果値のみ取得→scope終了後時計/ticket/hard gate再検査→同期付き公開、予算に解放/待機を含め、exact miss時に明示失敗、stop時drain前ACK禁止。実camera/IMU時刻domain検証、長時間epoch、#207 telemetry比較も残す。Node.js単体、C++、CI、実RTOS、lock/DMA/PSRAM競合、実機CPU・精度未検証。containerから直接GitHub cloneはDNSで不可、GitHub APIで読み書き。既存baseline・本番firmware・基本方針不変。
