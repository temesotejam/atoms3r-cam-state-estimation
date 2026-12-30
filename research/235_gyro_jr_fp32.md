# 235: FP32 SO(3) 右Jacobianの小角係数の安定化
2026-12-31 JST / 開始main 73e51f5c25f2250c46b0c5af26ca5bcee0bf4b0f

## 問い
#234のbridgeを純FP32 C++に移植する前に、#232–234のdouble演算で使用していた小角閾値1e-3 radをそのままfloatに移すと、右Jacobianの係数の桁落ちがどの程度になるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引末尾、#232–234、実clone_gyro_history.hpp（blob d9e5af2c913e5ae7c543e2b4d95fe4794ed9b9e6）確認。#234 push CI検索0件、成否不明。実historyの変更・接続はまだ行わない。

Jr(v)=I-A[v]x+B[v]x^2、t=||v||、A=(1-cos(t))/t^2、B=(t-sin(t))/t^3。小角で近接数の減算が起きる。s=t^2 とし、A=1/2-s/24+s^2/720、B=1/6-s/120+s^2/5040 をHorner形で計算する。次の打切り項はそれぞれ -s^3/40320、-s^3/362880。t=0.2なら絶対値約1.59e-9、1.76e-10（丸めを除く）。ゼロは級数で処理。既存モデルの数式・摂動規約は維持。

## 実行結果（ホスト）
tests/gyro_jr_fp32_host.cpp、blob e4f98e1518b3c0eccf1a335376ade5a01d78c741。x86_64、g++ Debian 14.2.0、C++11 -O2 -ffp-contract=off -Wall -Wextra、別途 -O1 -g -ffp-contract=off -fsanitize=address,undefined。両方を実際に実行し同一表示、assert/sanitizer PASS。候補係数はfloat演算とfloat sin/cos、参照・誤差評価はdouble。5閾値×40005=200025評価/実行。各閾値で10^-8～10^0.5 radの対数格子20001点、LCG seed235の合成20000点（dt 1–5ms、角速度ノルム0–40rad/s）、ゼロと閾値の隣接floatを含む4点。実センサ分布ではない。候補以外のJacobian行列演算、全prefix回転は未試験。

|級数閾値 rad|級数使用数/40005|max abs A error|max abs B error|max Jr係数起因Frobenius誤差|1区間bias角誤差上限 deg|
|---:|---:|---:|---:|---:|---:|
|0.001|11928|0.029000866|0.0553627922|4.12668851e-5|5.91104588e-6|
|0.05|25635|1.17812736e-5|1.50744723e-5|8.34459233e-7|1.19527481e-7|
|0.1|32635|2.90850135e-6|3.70321877e-6|4.18032989e-7|5.98788149e-8|
|0.2|37182|7.28781216e-7|9.58846212e-7|2.08556929e-7|2.98735795e-8|
|0.5|38119|3.93992199e-7|1.96367483e-7|2.79218223e-7|3.99950644e-8|

Frobenius誤差は、反対称[v]xと対称[v]x^2が直交するため sqrt(2*dA^2*t^2+2*dB^2*t^4) で計算。係数誤差の寄与だけ（行列構築・回転・累積のfloat丸めは含まない）。角誤差上限は dt=5ms、||db||=0.5rad/s を仮定して ||dJr||F*dt*||db|| を度に変換した試算であり、全姿勢精度の保証ではない。0.2radは1e-3radに比べ最大Jr係数誤差を約198分の1に低減。0.5radでは打切り寄与でJr誤差がやや増える。候補閾値0.2radは試験範囲での比較結果であり確定仕様ではない。格子の最大値は連続領域の厳密な誤差上界ではない。

## 資源と採否
級数枝はsの計算込みで概念上5乗算＋4加減算、比較1（定数はコンパイル時評価を想定）。三角関数2回・除算2回を回避（同じtが必要な回転Expの三角関数は別）。入力t<=0.2なら200Hz/40rad/sおよび1kHz/40rad/sの理想等間隔で全区間が級数対象。時刻ジッタ・実際のbias補正済みrateで判断。係数payload 8B、一時s 4B、永続RAMと画像バッファ追加0B（ABI/stack未計測）。既存Expからsin/cosを再利用する設計との比較も必要。正味500 cycle/更新節約と仮定すれば240MHz×2の全体CPUで200Hz 0.0208、1kHz 0.1042 percentage point節約。実測ではなく、J更新その他を含む純利益は未確認。三角関数/除算コストやコンパイラFMA・libmに依存する。入力有限性・範囲は本番callerで別途検査。今回の候補を本番へ無条件採用しない。

## 一次資料
- https://arxiv.org/abs/1512.02363 Forster et al., On-Manifold Preintegration, Eq.8, DOI 10.1109/TRO.2016.2597321。
- https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/performance/speed.html （単精度FPU、doubleソフトウェア、2026-12-31確認）。
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、BMI270、30fps、2026-12-31確認）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/73e51f5c25f2250c46b0c5af26ca5bcee0bf4b0f/tests/gyro_prefix_bridge_model.js

## 次
純FP32 C++ bridge全体、実gyro history preflight・D再利用とtarget cycle/WCET、共分散・owner確定・backlogと最低視覚頻度、#225/#223/#216/#217/#207統合。CI未登録、基本方針・本番ファームウェア変更なし、実機未接続。直接git接続はDNSエラー、GitHub APIで保存しホスト実行ソースblobを照合。
