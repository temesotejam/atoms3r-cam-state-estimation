# 238: 固定容量FP32 block事前積分と部分端点・gap検証
2026-12-31 JST / 開始main 7b127ddaae80b9d691487e45d7531b3f9d45594f

## 問い
#237のFP64モデルを、#236の純FP32回転/J核を再利用する固定容量C++11候補へ移植し、同じ100msの遅延で部分端点、履歴上書き、gap/epoch棄却、RAMを検証する。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#237と試験ソース、#236核、既存clone_gyro_history.hpp・clone_thermal_gyro_history.hppを確認。実履歴の補間（端点線形補間の区間平均角速度）に合わせ、#237の区間一定rateから変更した。100msは仮定。

## 実装と検証
tests/gyro_block_fp32_host.cpp。rawは両端rate、dt(us)、ID、gapを持つ。K区間の回転と右bias Jを合成し、完全blockと未完blockを保持。開始部分区間は alpha=(cut+dt)/(2dt) の補間で再計算する。開始IDとcutは呼出側が求める。対象は最新標本への非ゼロ長queryのみ。gapを含むblockは棄却するが、gap以降だけのraw部分区間は利用可能。epoch resetでheadを初期化し、古いepochを拒否。単一owner・連続pushを仮定し、block内部rawの全再検査を省略する。未知欠落はproducer側の明示gapに依存する。dt上限20msとrateノルム100rad/sは候補の保守的入力制限で、実機仕様ではない。自動時刻連続性/温度/可変maxGapは未統合。32bit IDがwrapする前にpushを拒否する（1kHz連続約49.7日でepoch更新が必要）。失敗時のout/costは更新しない。#236のソースをmain renameで再利用するため、未呼出の旧mainについて非void return警告が出る。実装分離時に解消する。

g++ Debian 14.2.0、x86_64、C++11、-O2 -ffp-contract=off、および -O1 -g -ffp-contract=off -fsanitize=address,undefined -fno-omit-frame-pointer。通常/ASan+UBSan各実行PASS。seed238、各6秒、整数us dt ±20%近似、3軸時変rate、3tickごと100ms、307tickごとgap。倍精度の同一区間平均・直接積分と比較。同じ一次近似との差（bias列）とbias変更後の直接積分との差（exact列）を区別する。正常5115、gap棄却1971、合計7086 query/実行、さらに古いepoch、上書き、欠損block、resetをassert検査。gapの頻度は合成ストレス条件で実機率ではない。

|Hz|K|正常/gap|最大名目差 deg|最大J差 s (Frobenius)|最大一次補正差 deg|変更bias直接積分との差 deg|最大step/compose|PC sizeof全体 B|
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
|200|4|373/21|1.9924e-5|3.1286e-8|2.3953e-5|0.022748|4/9|1444|
|200|8|373/21|2.5174e-5|3.2084e-8|2.3511e-5|0.022741|8/10|1264|
|200|16|373/21|2.9402e-5|3.3508e-8|2.8729e-5|0.022746|16/17|1144|
|1000|4|1332/636|4.7746e-5|4.0478e-8|4.3831e-5|0.022731|4/29|6544|
|1000|8|1332/636|3.4386e-5|3.6019e-8|3.3335e-5|0.022728|8/20|5584|
|1000|16|1332/636|3.4718e-5|3.4654e-8|3.6857e-5|0.022726|16/22|5104|

## 資源と限界
PC ABI raw=36B、block=60B。1kHz K8ではraw125*36=4500B、残り1084B（17完成block+52B未完+12B管理）。K4/8/16の総RAM差は上表。raw両端を重複保持する試験構造で、実history共用時は削減余地あり。#237理論block1072Bに対して実PC管理12B増。画像バッファ追加0B。queryは最大K個の個別step、最大K+ceil(N/K)+1 compose（端点探索を除く）。毎tickの維持費はstep+compose、既存D共有は未実施。10Hz/1kHzで仮定S=1000 C=300 cycle、#237のK8平均回数で維持費許容約1210 cycle/tick。新試験の平均値ではない。CPU時間実測・ESP32 ABI・共分散・実姿勢精度は未確認。一次補正と直接積分の約0.023deg差は数値精度と別。独立Jacobian検証でもない。

実履歴との重要な差: 既存非温度historyは単調絶対時刻・maxGapと区間内補間を毎walk検証、温度historyは左端温度補正と鮮度・epochを管理する。本候補のID/producer gapだけでは同等の契約を満たさない。次は共通ownerでの時刻→ID索引とgap/温度品質のblock要約、D共有の計測を行う。既存preflightをそのまま全走査するとCPU削減を相殺し得るため安全性と費用を比較する。

## 出典
- https://arxiv.org/abs/1512.02363 (Forster et al., SO(3)事前積分と一次bias補正)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (2026-12-31確認。240MHz dual core、30fps、8MB PSRAM。現在のC126-CAM/C126-CAM-V1B併記ページではBMI270のみ記載、旧C126-CAM表示 https://docs.m5stack.com/en/core/AtomS3R-CAM?sub_id=undefined ではBMM150記載あり。実機revision/磁気センサ有無を再確認すべきで、非搭載と断定しない。)
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/misc_system_api.html (将来のcore別cycle測定。使用SDKでAPI確認が必要)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7b127ddaae80b9d691487e45d7531b3f9d45594f/tests/gyro_bridge_fp32_host.cpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7b127ddaae80b9d691487e45d7531b3f9d45594f/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7b127ddaae80b9d691487e45d7531b3f9d45594f/include/clone_thermal_gyro_history.hpp

試験ソースのhost/GitHub blob一致: 504234f823ea826334b2f75115a151f4e0a71b6b、依存#236 blob: 1b7977f7a668de01861acbe5d60093fff7935c65。前回push CI検索0件、新CI未登録。直接git DNS失敗、APIで保存。基本方針・本番ファームウェア未変更。
