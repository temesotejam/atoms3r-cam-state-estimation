# 219 共通停止線形化と複数視覚結果の消費時再認可
2026-12-30 JST / 開始main ff85bb1037c68fa37d50200d6573d9487eba2017

## 問い・原典
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#216〜218、実pose_visual_commit.hpp、locked_camera_pool.hpp、既存host試験を確認。#218の最終commit push run照会は空でCI結果不明。#218は単一gate内でstop/commitを同期するが別gateへのstop通知間隔とsnapshot返却後の使用を保証しない。今回は同一frameの2channelを両方必要とする消費者に限定し、共通停止境界と使用時再検査を別々に比較する。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ff85bb1037c68fa37d50200d6573d9487eba2017/include/pose_visual_commit.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ff85bb1037c68fa37d50200d6573d9487eba2017/include/locked_camera_pool.hpp
- https://docs.m5stack.com/en/core/AtomS3R-CAM — 2x240MHz、カメラ最大30fps（公称）。
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html — us単調時計、deep sleepで原点変更。実固定SDKのclock/lock遅延は未確認。外部コード転用なし。

## 合成モデル
tests/pose_visual_group_stop_model.js（commit cd9888d3c4b295f1d2cc299e43ef9e23848e068a、blob 2870cfb09c8942bf8617fd7b44859832be373289）。V8で同じ関数を実行し、main再取得と文字列完全一致確認。A/B workerはbegin→release→commit、制御はstopA→stopB→ACK、消費者はsnapshot→use。各thread内順序を保つ11イベントの全92400順序、同一/異frame×age 8/20×deadline 9/20 = 8条件・739200順序、3方式計2217600 model runs。各イベントで仮想時計が1進む。stamp=0、期限・鮮度は排他的。物理msではない。各channelは単発、単一終端停止、1 worker/1 lease、順次一貫・メタデータイベント原子的、画像演算/lock待ち/実RTOSなし。比較:
1. 独立gateへ順次stop、両gateの停止かつbusyなしでACK。楽観的にsnapshot自体は両channel同時に取得可能と仮定。
2. 最初のstopで共通認可を失効、両結果を無効化、同じACK、snapshotコピーを再検査せず使用。
3. 共通stopと使用時再認可（同じ同期境界内で現在の有効性・鮮度・期限を照合）。同一frame必須。useは小さなメタデータ確定だけで、物理効果完了を意味しない。

## 結果（V8合成）
|同一frame/age/deadline|独立stop後publish|独立コピー不正使用|共通stopだけの不正使用|共通+再検査の不正使用|正当use|
|---|---:|---:|---:|---:|---:|
|yes/8/9|9030|80|80|0|0|
|yes/8/20|9030|80|80|0|0|
|yes/20/9|12180|60|60|0|20|
|yes/20/20|13860|60|60|0|20|
|no/各4条件合計|44100|0|0|0|0|
全739200順序で独立stop後publish 88200件（各順序最大1）、共通stopで0。snapshot取得後のstopまたは期限/鮮度超過による不正使用280件は共通stopだけでは残り、use再検査で0。厳しいage条件で正当useも0（最短でも8イベント必要）、ゆえに全棄却を精度向上と呼ばない。正当use計40件。全channel ACK成功493680、位置だけの独立oracleとのuse/ACK不一致0、早期ACK 0（ACKが全busyを検査するモデル契約下）。ACKがfalseの場合は後の再試行が必要。異frameは全拒否。別の静的epoch/seq照合216条件中210拒否・6許可。これは再起動状態機械の検証ではない。順序数は発生確率でない。

## 設計候補・資源
2つの独立gateを単に順次stopする代わりに、短い共通lockでstop/世代/busy mask/paired commitを管理。poolや演算はlock外、解放後に世代を照合。全channel busy maskが0になった時のみ停止ACK（task joinや他アプリpool drainとは区別）。世代は再利用禁止・枯渇時停止。snapshotの2結果は同一generation/seq/stampを検査し、別の処理で計算した値は最終の小さいcommit時に再検査。物理出力を保証するにはeffectの期限・実行上限・外部owner側との同期が別途必要。独立任意結果は必須補正を待たせない; この一括案は同一frame全結果が意味を持つアプリのみ。
候補追加メタデータ: uint64 generation + uint32 busy mask + uint32 flags=16B、既存2 Result相当80Bとlock/ABI/stack別。画像payload追加0B。2channel固定ならO(1)、一般N個の照合はO(N)。10Hz paired useに追加lock/clock各1回と仮定、100〜500 cycles/対なら2×240MHz全体0.000208〜0.001042%（待ち・時計・値照合・実演算除外）。既存2gate PC192Bとの実RAM比較はC++実装後。姿勢精度/観測頻度への効果は未測定。共通lock競合で逆に期限が悪化する可能性。

## 次・未検証
小型C++11共通owner候補、同一frame部分失敗と再取得、stop/revoke再試行ACK、世代枯渇・実pool別thread producer、use確定時の独立時計/効果期限、#216予約/#217carry/#207 telemetryとの統合。Node単体実行・C++・実RTOS・実機・精度は未検証。基本方針・既存baseline・本番firmware変更なし。
