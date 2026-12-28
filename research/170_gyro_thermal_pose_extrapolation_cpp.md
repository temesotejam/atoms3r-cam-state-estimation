# 170: 三角関数なしの短時間姿勢外挿C++候補と保守的L1誤差ゲート

2026-12-28 JST。開始main 866c78b52fd213192472d5bb2400abbbd40842ee。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、161/167/168/169、実quality latch・thermal live output・tiltを確認。169の合成外挿を独立C++11カーネルにする。既存baseline・本番・CI・方針は変更しない。

## 設計
Hamilton積、body→world、補正済みbody rate、rad単位。v=rate*h とし normalize(q*[1,v/2]) を直接計算する。指数との差は ||v||2-2atan(||v||2/2) <= ||v||2^3/12 <= ||v||1^3/12。L1で上界を求めれば追加sqrtが不要で、正規化用sqrtのみ。最大L1/L2はsqrt(3)、従って近似誤差の三次項を最大3sqrt(3)倍に過大評価し得る。総追加予算は B*h+A*h*h/2+||v||1^3/12+numericReserve。B/Aの真の上限と初期姿勢・時刻精度は別に検証する。floatの丸めは厳密外向き丸めではなく、reserve=2e-6radは試験仮定のみ。保証ではない。小角領域L1<=0.5rad、maxAge<=20msは局所候補の上限であり基本仕様変更ではない。

入力はownerで検証済みfull軸mask、姿勢元sampleと同時刻の温度・残差bias補正済みrate。異なる時刻、未来sample、期限超過、非有限値、無効norm、予算外を拒否。sampleUsとtargetUsを別保存する。false時outを変更しないため呼出側は必ず戻り値を判定し、旧outを正常利用しない。正規化可能性の検査は姿勢精度の証拠ではない。epoch/revision/generation/thermal provenanceと同時刻rateの実immutable snapshotは未接続。owner側の利用時再検証、並行invalidate、制御commit、欠測復旧はこの純粋関数の責務外。外挿結果をcanonical履歴へ戻さない。

## ホスト実行
x86_64 g++ Debian 14.2.0-19、実tilt.hppのblob一致 94f05cf1b9e693500867fb9caddfbe74885fafbd。直接git取得はDNS失敗、GitHub連携原文を転記しblob一致を確認。
- g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_pose_extrapolation_host.cpp -o /tmp/ase170test && /tmp/ase170test
- g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/clone_pose_extrapolation_host.cpp -o /tmp/ase170san && /tmp/ase170san

両方実行成功。169と同じ720条件、5 age×4 rate×4 accel×3 bias×3 direction。doubleの256分割中点指数積分を参照（数値真値代用）。age<=10ms、追加誤差予算0.25deg、真の合成B/Aを使用するoracleで、実オンライン推定ではない。採用408、拒否312、1548 checks PASS、採用時最大角度差0.200839495deg、最大予算との差0.085047458deg。169の厳密近似差使用oracle採用414と比較し、今回の保守的ゲートは6条件少ない。これは条件格子の差であり実運動の有効率ではない。受理側の上限と時刻、拒否時出力不変、NaN、未来、古さ、tiltのみ、過大回転、UINT64_MAX近傍を試験。全拒否理由の独立分類・実温度/rate・分布変化・数値境界の厳密検証は未実施。

## 資源
PC sizeof budget=24B/output=40B。常設バッファ・heap・画像追加0B（純粋関数。呼出側のsnapshot/stack/同期は別）。同時刻rateのfloat3 payload 12B、時刻を別保持なら8B追加、alignment別。O(1)、三角関数なし、normalizeのsqrt1回、L1はabs3+加算2。仮に500 cycles/読取で1kHzなら240MHz片core0.2083%、2core全体0.1042%。実機cycle/stack/CPU/競合は未測定。sqrt/除算の実費用、コンパイラの浮動小数点設定をtargetで検査する。倍精度はホスト参照だけ。ESP-IDFではFPU利用タスクのcore affinityに注意し、共有カメラ余力は実測で判定する。

## 一次資料
- https://arxiv.org/abs/1711.02508v1 （Solà 2017、body-rate右積、2026-12-28確認）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core、2026-12-28確認）
- https://documentation.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-reference/system/freertos_idf.html （FPU/doubleの説明、参照SDK v5.5.1、対象の固定SDKとは別、2026-12-28確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/866c78b52fd213192472d5bb2400abbbd40842ee/include/tilt.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/866c78b52fd213192472d5bb2400abbbd40842ee/research/169_gyro_thermal_publish_prediction.md

次: 161回帰、167保持とthermal liveの同時刻補正rate/quality ticket接続、失効時の旧copy競合、ESP32-S3 cycle測定、実B/A同定、FIFO・RTOS・CI。今回は局所C++ホスト検証のみ、実機・target build・CI・本番統合未実施。候補未採用。
