# 247: 12状態相対誤差resetの差分ヤコビアン安定化
2026-12-31 JST / 開始main 4f27b58653cb0158b673556924af3b3dcff0539b
README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#246/#078/#079、現行clone_joseph_update.hpp / clone_block_propagation.hppを確認。#246 head workflow検索0件、CI未確認。#246の次課題から、遅延観測cloneを含む12状態の非零注入resetだけを分離して検証する。

## 導出
右誤差 R_true=R Exp(e)、固定参照c、i=currentまたは観測時刻clone。M=R_i^T R_c、d_i=e_i-M e_c。注入角a_i,a_c、u=M a_c、delta=a_i-u（相対座標で得た補正量をそのまま保持する）。M_new=Exp(-a_i) M Exp(a_c)。相対reset G_rel=T_new G_abs T_old^-1 の i,c 交差ブロック C=Jr(a_i)M-M_new Jr(a_c)。J_l(v)=Exp(v)J_r(v) と回転共変性より
C=Exp(-a_i)[Jl(a_i)-Jl(u)]M.
大きさがほぼ同じ2行列を減算せず、X=[a_i]x、Y=[u]x、E=[delta]x とし D1=E, D_k=X D_(k-1)+E Y^(k-1) を使う。Jl(a_i)-Jl(u)=sum_{k>=1} D_k/(k+1)!。delta=0なら数値的にもC=0。k<=8の打切りで、max(||X||2,||Y||2)<=0.5なら差の作用素ノルム残差は ||E||2 sum_{k>=9} k*0.5^(k-1)/(k+1)! < 1.1e-8 ||E||2（理論、丸め別）。deltaを絶対注入角から再減算すると利点を失う。delta非零ならCは一般に非零であり、物理的な一次reset輸送項をゼロにするのは誤り。#078/#079のgauge履歴整合性問題の解決とは別。

## 実行した合成試験
tests/gyro_relative_reset_model.js（V8で実行、Node互換・外部依存なし）。[d_current,b,e_c,d_obs] の12状態。注入角norm 0/.01/.2/.45 rad、両相対注入norm 0/1e-10/1e-8/1e-6/1e-4/.01 rad、相対誤差標準偏差 0/1e-10/1e-6/1e-3、20決定論的乱数組/条件、独立回転M、相関PSD因子LL^T（FP32丸め後のPを両基準に共通使用）。注入値はストレス用に独立指定、実Josephから得た値ではない。係数生成Exp/Jrはdouble→FP32、行列積/累積はMath.fround（FMAなし）。比較は直接差FP32、差分級数8項FP32、20項double。doubleの直接差とも絶対誤差照合。相対6x6 posterior共分散ブロックのFrobenius相対誤差を評価、真値ゼロは別集計。結果:
```json
{
  "cases": 1920,
  "pairs": 3840,
  "zeroPairs": 640,
  "naiveZeroNonzero": 480,
  "stableZeroNonzero": 0,
  "naiveCMaxRel": 3772.8832505547084,
  "stableCMaxRel": 2.078889110158134e-7,
  "closedDoubleMaxAbs": 9.869515422224872e-15,
  "naivePMaxRel": 9612057.637222452,
  "stablePMaxRel": 2.995938561142147e-7,
  "naivePOver1pct": 799,
  "stablePOver1pct": 0,
  "zeroCPhysicalMax": 3.9907127821734005e-14,
  "omitCMaxRel": 1,
  "stablePMaxAbs": 1.0416638989709616e-11,
  "nonzeroPhysicalCoupling": 0.00707104817003227
}
```
全assert PASS。最大相対誤差は極小値を含むストレス値。共分散を意図的に小さくした条件で、直接差の丸め誤差が共通姿勢分散から相対分散へ混入する。差分級数は実際に存在するCを保持しながら数値的な混入を抑制。Cを強制ゼロにする対照は最大相対誤差1、輸送gaugeを保存する保証ではない。有限差分・観測更新・参照切替・連続NEES/NIS・FP32係数生成・実C++・Node CLIは未検証。

## 資源と実装契約
8項の密3x3積は1対22回（D更新14、Y累積6、末尾2）=594 MAC、2対1188 MAC/補正。10/30Hzで11880/35640 MAC/s、仮に10cycle/MACで240MHz両コア全体の0.02475/0.07425ポイント（係数生成、加算、共分散reset、メモリ、検査別・実測なし）。6行の交差ブロック72Bをreset時一時保持、級数は3x3行列約8個=288Bの一時領域設計例（実装sizeof未測定）。密12状態P576Bは既存と同じ。追加画像バッファ0B。毎IMU周期ではなく採用視覚補正時のみ。実JosephのH契約は絶対座標の参照/観測6列であり、相対座標は観測d_obsだけに作用するためAPIをそのまま置換しない。絶対注入角の上限検査、相対補正量保持、座標変換と所有者transactionを先に設計する。差分係数生成は低頻度補正の候補で、短い級数・疎演算・既存Jr共有の比較が必要。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà 2017、右誤差・SO(3) Jacobian/reset)
- https://docs.openvins.com/fej.html (一般VINSのFEJ・観測可能性、今回の差分級数と同一ではない)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core、GC0308最大30fps、2026-12-29のV1B BMM150削除を再確認)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4f27b58653cb0158b673556924af3b3dcff0539b/include/clone_joseph_update.hpp (blob 3ce19512317ee7b150ca07fc89416361656a25ee)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4f27b58653cb0158b673556924af3b3dcff0539b/research/246_gyro_relative_covariance_3d.md
外部コード移植なし。

## 次
相対座標のJoseph更新と遅延clone/参照昇格を一体の独立double参照で比較し、deltaの取得・有限注入時のgauge輸送を検証。#242 atomic D/F取得・cache stage、#243/#244 C++、cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針、本番、CI変更なし。実機未接続。
