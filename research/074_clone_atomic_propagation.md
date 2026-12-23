# 074: nominal姿勢・共分散・時刻の単一owner原子的伝播
2026-12-24 JST。開始main a1b67642c75fd772cab1de7288670c6b8c00f7aa。README、AGENTS、PROJECT_POLICY、TINY_NN、全進捗、067/073、tilt、rotation_prediction、clone_lifecycle、clone_block_propagation、clone_physical_noise、clone_joseph_updateを確認。073 CI run 51379303019 は22 jobs全success。実機未接続。

## 問いと一次資料
https://arxiv.org/abs/1711.02508 (Solà、局所右誤差)、https://docs.openvins.com/propagation_analytical (異なる座標規約、平均・共分散を同じ線形化条件で伝播)、https://docs.m5stack.com/ja/core/AtomS3R-CAM (240MHz dual core)。上流SHA未固定、外部コード移植なし。既存TiltのEuler+normalizeは基準として残し、clone推定器には物理Q・Fと同じ一定角速度Expを用いる。現行propagateCloneBlocksは全検査後にPをin-place更新し失敗時不変。CloneLifecycle::advanceは時刻逆行のみ拒否。そこで576BのP rollback copyを常時作らず、名目qとP、時刻を一致させられるか。

## 契約
単一owner、non-reentrant、他taskはownerが完成後に発行する別の同期済みsnapshotのみ読む（CPU命令としてatomicという意味ではない）。開始時にowner時刻とlifecycle時刻一致、active n=6/9/12、厳密単調us整数、gyroとbias有限を検査。初回の時刻anchorは別初期化。まずdtを整数差から秒へ変換、補正omega=gyro-bias、phi=omega*dtを共用。名目候補q'=normalize(q⊗Exp(phi))をlocalで生成、F/Q生成も成功を確認。次にpropagateCloneBlocksを呼ぶ。失敗時Pは既存契約で不変、候補q破棄。成功後は失敗しないq・timestampの代入のみ。lifecycleの時刻はowner単一時計への統合、または事前検査済みのno-fail内部commitが必要（現状getterなし）。事後に失敗可能なadvanceやコールバック、publishを挟まない。通常伝播はclone平均、bias、epoch、線形化revisionを変更しない。Pのclone交差相関は伝播する。補正時のrevision更新は別途。全状態不変とは推定値/時刻/共分散を指し、診断counter・外部鮮度無効フラグは別管理。
dt上限20msは既存Tiltの保守的gap契約に合わせた暫定案（071/073 kernelは100msまで）。gyro欠測の区間を新しいgyroで埋めない。失敗時は確定時刻を進めず、再試行は同一データの一過性失敗に限定、データ欠落/異常なら外部で無効化し明示再初期化。複数サブstepの全体rollbackは未対応。画像時刻の分割・再構成も別課題。時刻はuint64_tを使用し差分前に順序検査、浮動小数の絶対時刻にしない。

## 名目姿勢の近似
t=||phi||²<=1。Exp(phi)=[cos(sqrt(t)/2), phi*sin(sqrt(t)/2)/sqrt(t)]。前者の4次係数 [1,-1/8,1/384,-1/46080,1/10321920]、後者 [1/2,-1/48,1/3840,-1/645120,1/185794560]。8 Horner MAC、追加三角関数なし、q積・正規化は別。既存Euler近似の1rad単step誤差 0.07270478 rad (4.1657 deg)。大回転で名目とFを異なる離散化にしない。FP32実装でのFMA/FTZは未検証。

## 合成検証
tests/clone_atomic_propagation_model.js、seed74001、JS実行環境（Node CLI未実行）。FP32 froundで名目演算、6/9/12状態×4dt×100方向/回転量。実際のclone完全相関初期P、候補とcommit分離、独立double trig参照、独立密行列参照、2^53以上のBigInt時計を検証。結果 {"accepted":1200,"rejected":16400,"sequence":6000,"checks":62465,"maxAngleRad":0.000004158277144027203,"maxCovAbs":1.725290355025777e-9,"eulerErrorRad":0.07270478156306741}。棄却条件はnominal/transition/noise/lateの注入、重複/逆行/gap/NaN/過大回転/負密度/時計不一致/非対称P/負対角/非ゼロinactive。遅い失敗でqだけ変更する誤実装、およびPだけ変更して時刻更新前に中断する反例も確認。連続6000stepで一過性失敗を同じ入力で再試行。Fは合成一次bias結合、Qは合成対角であり、071/073の物理F/Qそのものを再実行したものではない。C++/並行task/長時間視覚更新/実機未検証。角度は数値誤差、精度実測でない。

## 資源
既存P576B、F72B、Q144B、伝播scratch192B。追加候補q16B+時刻8B=24B論理容量、補正omega/phi等の局所変数とstackは別。P全コピー方式との差は576Bの領域と、1stepあたり少なくとも576Bのコピー（read+write1152B）。1000Hzなら理論1.152MB/sの追加read/writeを回避。publish用snapshot/lockは別で、CPU改善率は未測定。仮に名目候補処理2000cycleなら240MHz片core8.33us、200/400/1000Hzで2core合計0.0833/0.1667/0.4167%（仮定、F/Q/Pや同期を含めない）。追加画像0B、C++固定容量を想定。

## 次回
実C++ヘッダで同一owner時刻・nominal・物理F/Q・block Pを結合し、失敗不変と長時間回帰を実際の既存部品で検証。D/C immutable snapshot、worker回収、補正交互試験、加速度観測の整合性、実機診断は後続。既存ファームと基本方針は変更しない。
