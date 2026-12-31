# 254: 入れ子相対誤差の閉ループへの重力観測接続（負の結果を含む）
2027-01-01 JST / 開始main 3cae8c3929cba517fb6897152f10ad6e9be9ccb7

## 問い
#252の真値残差・bias feedbackと#253のrank2重力観測を接続すると、tilt・全姿勢・数値精度は同時に改善するか。基本4文書、進捗索引（特に#140–148、#245–253）、#252/253本文・コードを確認。既存重力ゲートの再調査ではなく新しい相対状態への有限注入・reset接続を対象とする。

## 実装と条件
tests/gyro_nested_gravity_loop.js は #252 を基準にした独立探索コード。既存コード・CI・本番は変更しない。画像観測の採否・参照昇格/復帰直後の9状態で、現在時刻の重力を10Hz更新。H=[D,0,DM] (白色化), D=B[g]x/sigma, sigma=.004rad。Joseph、2自由度95% NISゲート5.991464547、絶対姿勢注入上限0.15rad。delta_i=d+M a, M'=Exp(-delta_i) M Exp(a)。resetの差分ブロックは#247/#252のcrossを再利用し、絶対9状態FP64参照・相対FP64・相対FP32模擬の3方式を比較。IMU200/1000Hz、画像10Hz、遅延0/10/40ms、静止/時変回転、重力有無の24列、各6秒。gyro/visual/gravityの独立LCG seedで、同じhz/spin間のgyro雑音列と視覚ノイズ列をモード・遅延間で共有（視覚撮像時刻は遅延により異なる）。加速度外乱なし、真値重力に回転雑音を付与、名目回転/係数はdouble。重力は遅延cloneが開いていない時刻だけに限定。#252の固定真値bias・雑音仮定を継承。

## V8合成結果
86400 IMU step、1440視覚観測（採用1258、NIS110、invalid72）、720重力観測（採用688、NIS32、角度上限0）。3方式の採否一致、zero lag 419/419保持。絶対/相対FP64共分散最大絶対差 8.6729e-13、白色化した瞬時Hn最大 5.5372e-13。以下は画像到着/重力更新後のサンプルをプールしたRMSE（biasは最終値）。

| モード | lag ms | 全姿勢 deg | tilt deg | bias rad/s | FP32局所P最大相対差 | FP32名目最大差 deg |
|---|---:|---:|---:|---:|---:|---:|
| 重力なし | 全 | 1.7711 | 1.3514 | 4.9887e-3 | 7.563e-5 | 1.950e-5 |
| 重力なし | 0 | 0.8986 | 0.8045 | 4.9414e-3 | 7.472e-5 | 1.588e-5 |
| 重力なし | 10 | 1.3535 | 1.0504 | 4.9865e-3 | 7.563e-5 | 1.454e-5 |
| 重力なし | 40 | 2.6020 | 1.9308 | 5.0378e-3 | 7.365e-5 | 1.950e-5 |
| 重力あり | 全 | 3.1260 | 0.1153 | 1.3043e-3 | 2.002e-3 | 3.643e-2 |
| 重力あり | 0 | 2.6695 | 0.1157 | 1.4448e-3 | 1.425e-3 | 1.085e-2 |
| 重力あり | 10 | 2.7882 | 0.1157 | 1.4178e-3 | 1.845e-3 | 3.643e-2 |
| 重力あり | 40 | 3.7967 | 0.1145 | 1.0029e-3 | 2.002e-3 | 2.347e-2 |

**負の結果:** 重力でtiltとbiasは改善するが、全姿勢RMSEは悪化。局所Hn=0は連続yaw gaugeの整合性や絶対yaw観測を保証しない。絶対/相対FP64の共分散一致だけでは、全体の推定整合性も保証しない。元の#252の数値基準（局所P相対差<=0.001、FP32名目差<=0.001deg）は今回いずれも未達。最大P差 2.0017e-3、名目差 3.6431e-2deg。閾値は変更せず originalLimits にfalseを出す。探索スクリプトは集計を最後まで出すが回帰合格とはしない。初回実行で旧assertが落ちたことを確認した。原因は未特定（共通yaw分散・線形化/注入輸送・有限精度・初期yawの不定性を切り分ける必要）。FP64共分散一致は局所モデルの代数検査に過ぎない。40msの共通乱数試験でも遅延で全姿勢誤差が大きくなる傾向が残る。NEES、全時刻の観測可能行列、並進外乱は未試験。採用保留。

## 資源（理論、実時間でない）
白色化2行のHは18 float=72B（参照項追加6 float=24B、#253）、9状態P=324B。密行列Joseph 2回の9x9積1458 MAC + K H 162 MAC + K K^T 162 MAC、reset 2回の9x9積1458 MAC、計3240 MAC/採用更新（S/K/基底/係数/差分生成・伝播・メモリ等は別）。10Hz全採用で32400 MAC/s、10 cycle/MAC仮定で両240MHzコア合計0.0675%（該当部分のみ、片コア0.135%）。疎ブロック化前の上限的な主要積の算定。画像バッファ追加0B、C++ scratchの正確なpeakは未設計、CPU/WCET未測定。10Hzは検証用で目標周期を変更しない。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà, ESKF injection/reset)
- https://docs.openvins.com/fej.html (global yaw, linearization consistency)
- https://docs.m5stack.com/ja/core/AtomS3R-CAM (240MHz dual core、2027-01-01 JST確認)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/3cae8c3929cba517fb6897152f10ad6e9be9ccb7/tests/gyro_nested_closed_loop.js
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/3cae8c3929cba517fb6897152f10ad6e9be9ccb7/tests/gyro_relative_gravity_jacobian.js
外部コード移植なし。

## 次
全姿勢悪化を重力有無のyaw整列後誤差、yaw gauge情報輸送、NIS/NEES、初期共通yaw分散・共通乱数複数seedで切り分ける。数値基準未達を調査し、重力頻度と並進外乱を追加。clone中の重力更新・実機は未検証。V1B磁気欠測監査、純FP32 C++・実画像/同期、#242 atomic D/F、#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合を継続。基本方針は変更しない。Node CLI/CI/target/実機未確認。
