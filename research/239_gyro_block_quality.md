# 239: 時刻索引とblock品質要約によるpreflight短縮
2026-12-31 JST / 開始main 13d674c7cd6f68b3dca5c988b23c94cc12d76d7c

## 問い・既存契約
#238のblock事前積分に、#230の温度品質付きpreflightと同じ区間品質判定を、全走査を避けて追加できるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#238報告・コード、clone_gyro_history.hpp と clone_thermal_gyro_history.hpp を確認した。従来の16標本履歴そのものは変更せず、25/125区間の比較モデルに契約を転写した。
既存walkは右標本のbrokenと区間全長をmaxGapと比較し、左標本の温度観測時刻に対して実際の区間右端hiのageを評価する。missing > stale > fresh > none。strictの温度棄却は全区間検査後なので、途中のgap/sampleエラーが優先される。ゼロ長はcoverage検査後ok/0/none。失敗時intervals=0、温度棄却以外quality=none。

## 方式
単調時刻のring上で end_i > start を二分探索し、端点にかかる区間は従来式でFP32補間、完全blockのみ要約を利用する。各blockに最大区間dt、観測済み区間の最大(右端時刻-左温度観測時刻)、missing、broken、全区間平均補正rateの非有限フラグを保持。maxAge/maxGapはqueryごとに変更可能。bad/未生成/tag不一致のblockは時系列順にrawへfallbackし、最初のgap/sampleの優先順位を保つ。strict温度のみを理由に早期棄却しない。右端が部分区間なら実際のhiでageを再判定する（全区間のageで判定すると誤棄却）。左端部分も再評価。countは元区間数であってblock数ではない。
単一owner・連続push・明示されたgap・世代一致を前提とする。要約が正しいことを前提とし、内部raw破損に耐える設計ではない。queryが発行した許可は予約ではなく、ownerが適用時にepoch/revisionと最新状態を検査する。実装では既存historyの温度観測時刻/補正値の単調保持・有限値入力検査、絶対時刻uint64、wrap回避、pushの原子性を維持する必要がある。

## V8合成試験（実機・Node CLI未実施）
tests/gyro_block_quality_model.js を実行した関数本体から生成。seed239、200/1000Hz、K=4/8/16、各2 epoch×3秒、dt±20%、100ms latest query・任意両端・ゼロ長・epoch/stale/wait/time拒否。nominalも起動時温度missingを含む。mixedは明示gap、可変maxGap/maxAge、スカラーFP32 overflowを含む。全62,343 queryで単純走査とstatus/count/qualityが一致。追加2件の部分右端温度境界assertも成功。
比較対象は同じ区間配列を使用した独立の線形走査制御フローで、区間補間関数は共有。mixedの極端な補正値は区間単位の数値異常テストであり、既存クラスの同じ温度観測時刻で補正変更禁止などpush契約の再現ではない。JS整数は2^53以下、3軸全体のC++/overflow、uint64境界は未検証。各Kは同一分布だが乱数列を引き継ぐため完全同一入力ではない。

### 100ms latest / nominal / 正常query
|Hz|K|query数|従来raw訪問平均|提案raw+block+二分比較平均|
|---:|---:|---:|---:|---:|
|200|4|388|24.97|13.13|
|200|8|388|24.97|14.57|
|200|16|388|24.97|21.21|
|1000|4|1935|124.88|35.08|
|1000|8|1934|124.90|26.57|
|1000|16|1934|124.90|28.37|

1kHz/K8では全nominal 8656 query、正常7865、温度棄却69、その他722。raw訪問670487→46617、block検査41873、二分比較41237。全queryの比較・訪問を同じ1単位と仮定すると平均77.46→14.99（80.7%減）、latest正常では124.90→26.57（78.7%減）。これはCPU cycleでない。最初/末尾header参照、bounds、更新費用、回転合成を含めない。mixed K8/1kHzは正常2679、温度340、gap3696、sample1219、その他722、全8656一致。mixedでは100ms latest正常0（意図的に高頻度gap等を注入）、実機採用率の予測には使えない。
正常完全blockはO(log N + N/K + K)（任意両端の端点部分は最大2(K-1)区間、latest未完blockの扱いは別）。悪条件のfallbackで最悪O(N)を許容する。既存の線形walkは短いqueryでも先頭から走査するため、二分探索単体の寄与とblock要約の寄与は次回分離評価する。

## 資源・採用判断
追加品質payloadを uint64 maxAge + uint32 maxDt + flags + padding = 16B/要約と仮定。#238の1kHz/K8の17完成+1未完blockで288B（ABI未測定、既存badの共用・alignmentで変化）。既存実historyの絶対時刻を共用できない場合、#238 rawのdtに加え125個のuint64時刻で少なくとも1000B追加（seed境界、alignment別）。画像追加0B。毎tickの比較・最大値更新・補正rate有限判定の維持費用を含める必要がある。
仮に同一費用100 cycle/訪問、10Hz視覚補正、1kHz IMUなら、正常latestで約98.33*100*10/1000=98.33 cycle/tickの追加維持費が損益分岐点（headerや処理差を無視した仮定）。品質要約を別処理として追加すると相殺し得るので、既存gyro校正/事前積分から有限性や時刻を共有する。実CPU時間、画像処理余力、姿勢誤差は未測定。本試験は品質判定のみで回転/J/共分散を計算しない。

## 出典と次
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/13d674c7cd6f68b3dca5c988b23c94cc12d76d7c/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/13d674c7cd6f68b3dca5c988b23c94cc12d76d7c/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/13d674c7cd6f68b3dca5c988b23c94cc12d76d7c/tests/gyro_block_fp32_host.cpp
- https://docs.m5stack.com/en/core/AtomS3R-CAM (2026-12-31再確認、240MHz dual core、GC0308最大30fps、BMI270、8MB PSRAM。BMM150記載差は#238参照。)
次は同一入力でbinary-only/要約併用の比較、固定容量C++11と実history push契約の接続、uint64/FP32境界、既存回転演算共用とtarget cycle/WCET。#238の前回push CI検索0件、新CI未登録。基本方針・本番ファームウェアは未変更。
試験ファイルはV8実行関数から生成しGitHub読戻しで文字列一致、blob 1f28d1ba4468875b3ad38166ba54152c61854916。Node CLI/ESP32/実機/CI未検証。
