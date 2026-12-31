# 250: 3D入れ子相対誤差の連続伝播・棄却時の回転輸送
2026-12-31 JST / 開始main c39f81d6686bef5c2bfe9331cf18c2172c90d849
README、AGENTS、PROJECT_POLICY、TINY_NN、索引、#248/#249、現行clone_joseph_update.hpp (blob 3ce19512317ee7b150ca07fc89416361656a25ee) を確認。#249 push CI success。単軸から3Dへの拡張の第1段階として、有限注入と切り離して伝播・clone・棄却/昇格の座標契約を検査する。

## モデル
右誤差、通常 [r,b,c]、遅延clone [l,b,c,d]、C=R_o^T R_c、N=R_i^T R_o。r=e_i-M e_c、d=e_o-C e_c、l=e_i-N e_o。一定角速度の1標本で A=Exp(-[omega]dt)、B=-dt Jr(omega dt)、Fの先頭ブロック[A B]。A,Jrは12項級数のdouble生成。Qは角度の独立軸雑音密度の二乗×dt（異方性）、bias random walk 1e-8×dtの終端注入という仮定。区間内bias雑音から角度への積分・交差Qは省略（厳密連続Qではない）。名目C,Nはdoubleで保持。受理時は [l,b,d+C c]、旧参照維持の棄却時は [l+N d,b,c]。後者も全交差共分散を輸送する。白色化Hはdのrank1–3行、NIS=z^T S^-1 z、閾値9は試験用。受理z=0、非零は100の意図的外れ値だけ、NaNも試す。したがって名目注入/resetは恒等、補正上限・有限注入は今回対象外。
比較: 入れ子FP64、入れ子FP32模擬（Math.fround積/累積、非FMA）、共通絶対分散のみ+0.9rad²の入れ子FP32、絶対座標[e_i,b,e_c,e_o]のFP64（Hに-Cを含め、clone/昇格を別経路で計算）。絶対参照を最後に相対へ変換。観測棄却時にprior参照が変わらないことも検査する。

## 結果
tests/gyro_nested_sequence_3d_zero_innovation.js (V8で実行、外部依存なし、blob e526f5461a92d89af407f62ba44e5758b38b54aa)。
200/1000Hz、10Hz視覚、遅延0/1/10標本、gyro雑音密度1e-5/.005、静止/時変3D、各8観測。
```json
{"sequences":24,"frames":192,"steps":11520,"accept":96,"nis":48,"invalid":48,"zeroLag":32,"zeroLagLost":0,"maxRelativeLocalFP32":0.00002575356528404843,"maxAbsoluteReferenceDifference":1.2320597711960208e-14,"maxGaugeLocalDifference":0,"maxWrongRejectLocalRelative":0.030545311100026132,"decisionMismatch":0,"maxNisRelative":3.095980078970939e-7}
```
全assert PASS。相対+bias 6x6のFrobenius相対誤差最大2.575e-5、絶対参照からの全9x9絶対Frobenius差最大1.232e-14（混合単位の数値比較）、NIS最大相対差3.096e-7。受理ゼロlagの角度分散と角度-bias相関のゼロを32/32維持。追加の独立な共通絶対姿勢分散は局所6x6をbit単位で変化させなかった。これは重力なし・零注入・初期共通分散独立という限定条件で、非線形gauge整合性/NEES/真値精度を保証しない。棄却時にNをIと誤実装した反例では角度3x3の相対Frobenius差が最大3.055%に達した。実環境の誤差率ではない。

## 資源（理論）
12状態密FP32 P576B、復帰後9状態324B、追加画像0B。棄却時の角度Prr=Pll+N Pdl+Pld N^T+N Pdd N^T、交差Prx=Plx+N Pdx (x=b,c)。3x3積5回=135 MAC、加算45回（対称性活用、転置/コピー別）、一時3x3 2本なら72B、実装時再利用可。30Hz全棄却なら4050 MAC/s、仮に10cycle/MAC・240MHz両コア合計で0.00844%（当該MACのみ、他演算/メモリアクセス/分岐別）。既存の密TPTとは異なる疎演算案であり、CPU時間未測定。Nは既存名目回転を共用できれば追加保持0B、専用なら36B。遅延中に新参照を仮確保するbankの実寿命は未統合。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà, right-error/IMU誤差運動学)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core; V1B BMM150削除は#240で既確認)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c39f81d6686bef5c2bfe9331cf18c2172c90d849/include/clone_joseph_update.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c39f81d6686bef5c2bfe9331cf18c2172c90d849/research/249_gyro_nested_sequence_scalar.md
外部コード移植なし。

## 次
3D連続有限注入と#247差分reset/絶対注入上限を統合し、独立絶対参照と比較。重力観測・gauge輸送、bank owner契約、C++11、cycle/WCET。#242 atomic D/F、#243/#244 C++、backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。Node CLI/新CI/ターゲット/実機未検証。基本方針・本番・CI変更なし。
