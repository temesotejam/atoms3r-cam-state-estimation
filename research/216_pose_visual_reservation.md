# 216 必須視覚観測の予約と任意chunkの分離
2026-12-30 JST / 開始main a6b8359f0948149bbbc8ea4a95fe8aa8bc0fe60c

## 問いと確認
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#201/#202/#207/#215を確認。#202の任意画像chunk抑制を視覚補正まで適用すると、姿勢期限の悪化に対して視覚観測まで停止する可能性がある。独立の必須観測予約で改善するか、観測不能を正常と誤認しないかを比較。今回は#207の実機比較ではなく、その後のadmission設計に限定する。

## 原典
- https://docs.m5stack.com/ja/core/AtomS3R-CAM — 240MHz×2、最大30fps（公称、実効頻度ではない）。
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html — 64bit us時計、callback遅延・deep sleep後の時計domain変更。
- https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h — camera_fb_t.timestamp は最初のDMA bufferの起動後時刻。現行masterの記述であり固定SDKの実際のstamp・露光代表時刻・IMU同期を保証しない。#201の固定SDK参照も参照候補。外部コード転用なし。

## 設計仮説
100ms枠で新規視覚補正を最大1回試みる（暫定10Hz目標、補正成功頻度の保証ではない）。任意chunkのsoft gate（前窓の姿勢timing feedback）と全作業に優先するhard gate（停止/物理期限・資源の独立認可）を区別する。hard gateの実装・予算は未確定、soft異常中も必須処理が安全に実行できるとの仮定でのみ独立許可する。hard vetoは上書きしない。視覚補正を先に試み、残余で最大4任意chunk。観測失敗だけで他アプリを恒久停止しない。実画像をlease中のみ利用し、既存pool契約のままとする案（今回lease実装/競合試験なし）。
開始条件 now+cost_est+margin < min(windowEnd,capture+ageLimit) に加え単調なframe ID/時刻、時計domain一致、独立hard許可。完了時に実finishが両期限未満、品質合格、現行ticketを再確認して補正採用。合成モデルは単一worker・同一domain・固定hard/quality/ticketを仮定し、ticket失効競合は含まない。無効・古い・重複観測では鮮度を延長しない。利用時には最後の採用capture時刻から経過時間を算出し、起動直後や期限到達時を劣化/未観測として扱う。受信/処理完了時刻はcapture代替にしない。視覚鮮度は姿勢精度や絶対Yawの保証ではない。

## V8合成試験
tests/pose_visual_reservation_model.js（commit 6502a1e4fe67bd86fc69bc038c63f78369e49d1e）のexperiment関数をV8で実行。100窓/10秒、通常開始20ms、late条件60ms、観測12ms、任意chunk8ms×最大4、余裕1ms、captureは通常開始5ms前、ageLimit=150ms（全て仮定、確定仕様ではない）。30〜39窓のみ外乱。shared=任意先行・soft gate共有、separate=任意先行・必須soft gate独立、reserve=必須先行・必須soft gate独立。overrun=観測90ms実行、見積12msのまま。stale=170ms遅れ、duplicate=同じ29番frame、texture=品質不合格、hard=独立veto。各窓で時刻をリセットする独立fixture（overrun繰越なし、RTOS/DMA/PSRAM競合/実追跡/lease競合なし）。
各セル: 採用数/任意chunk数/鮮度有効時間率（%）。鮮度率は10秒のうち採用完了〜capture+150msの有効区間の和（次の採用で区切る）。起動直後を含む。
|条件|shared|separate|reserve|
|---|---:|---:|---:|
|clean|100/400/99.36|100/400/99.36|100/400/99.68|
|late|90/400/89.37|90/400/89.37|100/390/99.61|
|soft|90/360/89.37|100/360/99.36|100/360/99.68|
|hard|90/360/89.37|90/360/89.37|90/360/90.01|
|texture|90/400/89.37|90/400/89.37|90/400/90.01|
|stale|90/400/89.37|90/400/89.37|90/400/90.01|
|duplicate|90/400/89.37|90/400/89.37|90/400/90.01|
|overrun|90/400/89.37|90/400/89.37|90/360/90.01|

late最大採用完了間隔1100ms→140ms、soft 1100ms→100ms。hard/texture/stale/duplicateでは予約しても10観測欠落。texture時は任意400件維持。overrunは全方式10件の枠期限超過が残り、予約が実行時間上限を保証しない反例。独立整数境界列挙1728条件×2=3456 oracle比較PASS、96開始許可、29採用、品質合格なのに完了期限で拒否19条件。8シナリオ×3方式×100窓=2400窓試行。条件数は発生確率ではない。実際の補正誤差改善は測っていない。

## 資源試算と採用判断
12ms/観測を純CPU時間と仮定すれば10Hzで2コア合計6%、8ms/chunk×4×10Hzなら16%、合計22%（既存IMU/OS/driverを含まないので30%全体目標への適合を保証しない）。lateで任意10chunk減/10秒=80ms CPU時間/10秒、2コア合計0.4ポイント減、観測10回増=120ms/10秒、0.6ポイント増、差引0.2ポイント増。softでも必須10回増で0.6ポイント増（shared比較）。実際のCPU時間とwall timeは別。
追加永続状態の候補: int64 capture、uint64 seq、uint32 flags、uint32 domain=24B（alignment/既存snapshot/同期/設定を除く理論値）、画像payload 0B（既存leaseを仮定）。1観測admission+完了判定と最大4任意admission、最大60判定/s、各100〜500 cycles仮定でdual全体0.00125〜0.00625%、時計・ロック・同期・lease費用別。判定O(1)、追跡処理自身の計算量とは別。
別gateだけではlateで観測が失われるので、独立hard認可+必須先行案を候補とする。ただし優先順位変更による他アプリの期限・lease滞留も測る。実観測が不足したら負荷を無制限に増やさず鮮度/理由を通知。150msは説明用閾値であり、角速度・ジャイロbias・観測品質と結び付けた校正が必要。

## 次・未検証
Node.js単体実行、C++、実画像、実hard gate/姿勢deadline、時刻domain/ticket再検査、lease acquire/releaseと他アプリ期限、繰越・RTOS並行動作、実機CPU・姿勢精度未検証。次は有界lease付きC++ candidate、完了時計・鮮度・停止時のlease解放、overrun繰越反例と#207 telemetry比較。既存baseline、本番firmware、基本方針は不変。
