# 169: 保持姿勢の短時間外挿と誤差予算

2026-12-28 JST。開始main ea3847a499754b9c622d4b272197973fb60c66d7。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、167/168、実quality latch・mailbox・thermal live outputを確認。127/128の観測済み履歴replayとは異なり、公開済みsampleから読取時刻までの未観測運動の外挿を評価する。既存baseline・本番・CI・方針は維持。候補未採用。

## 問い・契約

168の400Hz/C2.6ms/P5msで有効sample age最大7.5ms。100deg/sの一定運動なら保持誤差0.75deg。sample時点の補正済みbody角速度を用いる短時間外挿で減らせるか。Hamilton積、body→world、右から増分を掛ける: q_pred=q_s⊗Exp(omega_s*h)。低負荷候補は Exp(v) を normalize([1,v/2]) で近似。角度は内部rad、以下の誤差表はdeg。

SO(3)距離の三角不等式と回転の等長性から、同じ初期姿勢、角速度誤差norm<=B、body角加速度norm<=Aなら追加誤差<=B*h+A*h²/2（初期姿勢誤差は別途加算）。正規化一次近似の角度差は x-2 atan(x/2)、x=norm(omega_s*h) rad、x³/12以下。従って初期姿勢・角速度誤差・角加速度の検証済み上限があれば合算して期限を決定できる。ただし実機の上限は未同定で、統計的品質指標も保証ではない。

元sampleUs、予測対象時刻、epoch/revision/generation、軸mask、thermal provenanceを別に保持。ThermalLiveOutputには角速度がないため、元sampleと同時刻の温度・残差bias補正済み角速度を同一immutable snapshotに追加する必要がある。最新角速度を古い姿勢と無条件に混ぜない。予測はread-only、canonical積分・history・anchorに書き戻さない。元の鮮度/失効・strict品質・full姿勢の検証が先。gapやresetで失効した姿勢を外挿で復旧させない。現在時刻への再刻印でsample ageを消さない。観測済みreplayを置き換えるものではない。既取得copyの失効・actuator commitは別契約。

## 合成試験

tests/clone_thermal_publish_prediction_model.js の experiment をV8で実行（Node CLI未実行）。5 age×4 rate×4 accel×3 bias×3 direction=720条件、3296 assertions PASS。age=2.5/5/7.5/10/20ms、初期角速度0/100/500/1000deg/s、body角加速度0/1000/5000/20000deg/s²、角速度誤差0/2/20deg/s（y軸固定）、加速度は初期rateと平行/反平行/直交。初期姿勢は固定非単位回転（unit quaternion）。真値代用は256分割中点指数積分、128分割との最大差1.060e-5deg（厳密真値ではない）。誤差はSO(3)最短角度。条件は等重みストレス格子、実世界の分布ではない。

| age ms | 保持 RMS deg | 指数外挿 RMS deg | 一次正規化 RMS deg | 一次最大 deg | 予算通過数/144 |
|---:|---:|---:|---:|---:|---:|
|2.5|1.4035|0.0416|0.0416|0.0803|144|
|5|2.8092|0.1372|0.1372|0.2722|111|
|7.5|4.2194|0.2964|0.2964|0.5924|96|
|10|5.6362|0.5199|0.5200|1.0444|63|
|20|11.4131|2.0584|2.0608|4.2179|0|

予算通過はage<=10ms、合成入力の真のB/Aを上限として追加誤差0.25deg以内とする仮のoracle判定（オンライン推定できることを意味しない）。通過条件の最大一次誤差は0.2500deg。全条件で指数・一次の誤差上限検査を通過。指数近似差最大0.1996deg（20ms含む）。指数外挿が保持より悪化する条件も111/720。真の静止で偽rate20deg/sなら10msで0→0.2000deg、運動が急反転して仮の加速度上限を破れば10.0000deg誤差の反例。予測採用は条件付きとし、単なる新鮮時刻表示や無条件補償は禁止。

## 資源と精度の試算

角速度float3で既存snapshotに12B payload追加（alignment/品質・時刻管理領域別）。別時刻を保存するならuint64_t追加8B。画像0B、固定容量、1回O(1)。一次近似はvの3乗算、半角3乗算、4成分ノルム・正規化、Hamilton積16乗算12加減算、sqrt/逆数等。実コード/ABI/stack/ロック/CPU時間未測定。仮に全費用500cycles/読取なら1kHzで片core0.208%、2core全体0.104%（240MHz、他処理除外）。指数版のsin/cosの費用は未計測。小角近似の演算削減と追加角誤差は実機で比較する。例: B=2deg/s,A=5000deg/s²,h=7.5msなら追加指数誤差上限0.155625deg、保持は100deg/s初速なら上限0.890625deg。初期姿勢誤差・同期誤差・温度補正誤差が別途存在。

## 原典
- https://arxiv.org/abs/1711.02508 （Joan Solà, 2017, §4.6.1のbody-rate右積・指数積分、2026-12-28確認）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core、2026-12-28確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ea3847a499754b9c622d4b272197973fb60c66d7/include/clone_thermal_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ea3847a499754b9c622d4b272197973fb60c66d7/research/168_gyro_thermal_publish_coalescing.md

次: 161 C++回帰、167保持API、同時刻補正rateを載せるimmutable snapshot、予測のC++/実ESP32 cycle計測、実運動でのB/A上限校正、FIFO/RTOS/CI。今回は合成のみ、実機・C++・CI未実施。
