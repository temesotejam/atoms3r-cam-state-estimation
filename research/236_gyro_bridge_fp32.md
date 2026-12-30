# 236: 純FP32 prefix/bridge核の標本端点C++検証
2026-12-31 JST / 開始main 8886b2b7313e0e904b996a11557666691d5fc76a

## 問い
#235の小角係数を#234のbridge核に入れ、格納だけでなく回転・Jの演算全体をfloatにした場合、16標本ringの再基準化境界で直接積分とどの程度一致するか。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引末尾、#234/#235と各試験をmainから確認。#235 push CI検索0件（成否不明）。

右摂動、compose(A,B)=(AB,R_B^T J_A+J_B)、segment(A,B)=(A^-1 B,J_B-R_(A^-1 B)^T J_A)。境界では最後の区間を含む旧終端を保存し、新基準を単位元にする。今回は標本端点から最新標本までのクエリだけに限定。区間回転はbias補正済みの一定rateを入力（#234のraw補間、部分端点、温度・epoch判定は未移植）。Dの再利用を可能にするためpushには計算済み(q,J)を渡すが、実IMU kernelとの共有は未実装。生産実装ではない。

## ホスト実行
tests/gyro_bridge_fp32_host.cpp、blob 1b7977f7a668de01861acbe5d60093fff7935c65。x86_64 g++ Debian 14.2.0、C++11 -O2 -ffp-contract=off -Wall -Wextra と -O1 -g -ffp-contract=off -fsanitize=address,undefined -no-pie の2実行、同一出力・assert/sanitizer PASS。入力・候補計算float、参照・誤差評価double。同一数式のdouble直接積分を参照にしたため独立したJacobian検証ではない。seed 236、200/1000Hz各10秒相当、dt±20% jitter、3軸時変rate、db=(.3,-.4,0) rad/s、各tick長さ0..15全クエリ。最大姿勢差は四元数相対回転で評価。合計575370正常query（境界117750）、各境界でbridge欠損拒否、全36000tickで範囲外2種拒否（72000件）。実観測の分布ではない。

|Hz|B|正常query|境界|max nominal deg|max J Frobenius s|max bias-corrected numerical deg|max vs changed-bias direct deg|
|---:|---:|---:|---:|---:|---:|---:|---:|
|200|16|31895|14895|3.47844e-5|4.21857e-8|3.90227e-5|0.0138041|
|200|64|31895|3720|4.12540e-5|1.28369e-7|4.40226e-5|0.0137913|
|200|256|31895|840|4.84394e-5|8.58203e-7|5.16289e-5|0.0137959|
|1000|16|159895|74895|9.56435e-6|5.89294e-9|1.03304e-5|0.000152870|
|1000|64|159895|18720|4.31114e-5|5.19690e-8|4.21838e-5|0.000161688|
|1000|256|159895|4680|4.99366e-5|2.08635e-7|5.01051e-5|0.000158516|

全条件でJ<1e-4 s、名目/一次補正数値差<0.001degのassert通過。一次補正の線形化誤差（変更bias直接積分との差）は数値誤差より大きい。特に200Hz最長区間では約0.014deg。物理的な姿勢精度、連続領域の上限ではない。1kHzの最長15区間は200Hzより短いため、周波数自体による精度向上と解釈しない。

## 資源と採否
- PC sizeof(P<float>)=52B、sizeof(Ring)=1084B（16×60B entry、現在prefix/bridge各52B、20B管理情報）。raw IMU履歴は別。現prefixは最新entryと重複しており52B削減候補。追加画像0B。実機ABI/stack未測定。
- 標本端点既知なら最大15個の区間step（指数15回＋Jr15回）を同一block segment1回、境界segment1+compose1回に置換。一次bias補正指数1回は共通。実history品質検査・探索は別。prefix維持は毎IMU tickに1 compose/Jr計算を要する。
- 10Hz、毎回15区間、200/1000Hzの場合、回転指数を別計算するなら追加150→200/1000回/s（補正共通分除く）、既存Dを完全共有なら追加query指数150→0回/s。ただしJr更新とcompose、正規化、メモリ費用は残る。損益分岐は C_maint < (10/f_IMU)*(15*C_step-C_query) cycle/tick。例えば差分15000cycle/query仮定なら750/150cycle/tick以下。全体CPUに換算するには480MHz相当で割る。実測ではない。短いqueryでは条件がさらに厳しくなる。
- 固定16標本では公称200Hzで75ms、1kHzで15msしか保持できない。実測視覚遅延に応じ容量・履歴表現を設計し直す必要がある。200Hzと1kHzの同一遅延比較も今後必要。実機上の速度測定なし。

## 出典
- https://arxiv.org/abs/1512.02363 Forster et al., On-Manifold Preintegration (SO(3), 右摂動・bias一次補正)
- https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/performance/speed.html 単精度FPUとdoubleソフトウェア、2026-12-31確認。
- https://docs.m5stack.com/en/core/AtomS3R-CAM 240MHz dual-core、2026-12-31確認。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8886b2b7313e0e904b996a11557666691d5fc76a/tests/gyro_jr_fp32_host.cpp

## 次
同一物理遅延の容量・演算予算と、D共有を前提にしたJ更新費用のtarget計測。実history preflight、部分端点、gap/epoch/温度、covariance、owner確定、backlogと最低視覚頻度、#225/#223/#216/#217/#207統合。基本方針・本番ファームウェア変更なし、CI未登録、ESP32-S3/実機未検証。直接git DNS失敗、GitHub APIで書き込み・blob照合。
