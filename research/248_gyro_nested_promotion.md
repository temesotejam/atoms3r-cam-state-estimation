# 248: 遅延cloneの入れ子相対誤差・Joseph更新・参照昇格
2026-12-31 JST / 開始main eb10769fa6428e0a8d0a60314398280fb7f2b9e5
README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引末尾、#246/#247、現行clone_joseph_update.hpp（blob 3ce19512317ee7b150ca07fc89416361656a25ee）と#247試験を確認。#247の次課題から参照昇格時の新しい桁落ちに焦点を当てる。既存本番ヘッダは変更しない。

## 座標と導出
右誤差 e、旧参照 c、遅延観測 o、現在 i。M=R_o^T R_c、N=R_i^T R_o、d=e_o-M e_c。従来の [d_i,b,e_c,d] では昇格時 l=d_i-N d を求めるため、遅延区間が極短いとFP32の差分で分散が失われる。候補は観測clone作成時に l=0 と cross=0 を直接初期化し [l,b,e_c,d] を保持する。後続IMU伝播では l'=A l+B e_b+w（観測姿勢固定、N'=A N）。観測Hは d の列のみ。Josephで得る補正量 a_c, delta_d, delta_l を直接保持し、a_o=M a_c+delta_d、a_i=N a_o+delta_l とする。#247の差分級数 C_l=Jr(a_i)N-N_new Jr(a_o) を delta_l から計算。resetは l'=Jr(a_i)l+C_l d+C_l M e_c、d'=Jr(a_o)d+C_d e_c、e_c'=Jr(a_c)e_c。昇格後 [l',b,e_o']、e_o'=d'+M_new e_c'。lの差分不要。T P T^T は相関を維持する周辺化であり、旧参照の情報を単純にゼロ化しない。有限注入のgauge整合性を保証するものではない。

## 合成検証
tests/gyro_nested_promotion_model.js（V8実行、外部依存なし、コードblob 36d54645ab29a91bdce2c852a20127eab7d67f47）。rank 1/2/3、lag標準偏差0/1e-10/1e-8/1e-6/1e-4/.01 rad、観測相対誤差標準偏差1e-4/.01/.1 rad、観測雑音比.001/.1/10、8決定論的乱数組。相関付き因子LL^TをFP32丸めし両方式へ供給。独立な3D回転M,N、白色化H・残差、Cholesky solve、Joseph、非零注入reset（8項差分級数）、9状態昇格を比較。係数生成double、積/累積Math.fround（FMAなし）。比較は入れ子double（20項）、従来座標double、入れ子FP32、従来FP32（従来にも安定resetを適用し昇格差分に着目）。従来座標doubleは絶対差のみ確認。試験は単回観測・合成priorであり実IMU連続伝播・実画像・NISゲート・NEESは未検証。
```json
{
  "cases": 1296,
  "zeroLag": 216,
  "nonzeroLag": 1080,
  "nestedZeroLost": 0,
  "flatZeroLost": 216,
  "nestedOver1pct": 0,
  "flatOver1pct": 648,
  "nestedMaxRel": 4.065213743368334e-7,
  "flatMaxRel": 340295865532.7363,
  "doubleMaxAbs": 2.1138803947851366e-15,
  "nestedFullMaxAbs": 5.743370700315919e-8,
  "flatFullMaxAbs": 5.743419262102079e-8,
  "maxAngle": 0.003614872677291351,
  "flatNonpositive": 483,
  "nestedNonpositive": 0
}
```
全assert PASS。ゼロlagを厳密維持し、非零lag相対共分散の1%超誤差を抑制。最大誤差は人工的な弱分散条件を含み、実機の失敗率ではない。従来座標の大きな共通相対分散からの減算が原因。入れ子方式の優位は保持開始時に既知のゼロlagを直接構築できることに依存し、既存の丸め済み絶対共分散から精度を復元できない。

## 資源
12状態密FP32 P=576B、昇格後9状態324B、従来と同じ。N,M保持は2行列72B（既存名目相対回転共用なら追加0）。Hが3列のみなので U の理論MAC=12*3*r（従来6列の72*rから半減）、r=3で216→108。resetのC_l M は27 MAC/採用観測、#247級数2対1188 MACは共通。追加画像0B。本試験の密行列コードは参照用で上記疎実装のCPU測定ではない。10/30Hzで27 MAC/回の増分は270/810 MAC/s、仮に10cycle/MAC・240MHz両コアなら0.0005625/0.0016875ポイント（他演算別）。観測境界のcopyとlag直接初期化、相関・バイアス更新の一体transactionが必要。現行C++ APIは絶対座標H6列でありそのまま置換不可。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà、右誤差・reset)
- https://docs.openvins.com/update.html (線形観測更新)
- https://docs.openvins.com/classov__msckf_1_1StateHelper.html (clone/marginalization; 本候補と同一ではない)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core、V1B BMM150削除再確認)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/eb10769fa6428e0a8d0a60314398280fb7f2b9e5/include/clone_joseph_update.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/eb10769fa6428e0a8d0a60314398280fb7f2b9e5/research/247_gyro_relative_reset.md
外部コード移植なし。

## 次
連続IMU→clone→観測→昇格を繰返す独立参照、NIS/補正上限（絶対注入角）・gauge輸送・拒否時不変性、重力観測とowner契約、C++11候補とcycle/WCET。#242 atomic D/F取得、#243/#244 C++、backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。実機未接続、Node CLI/CI/実C++未検証。基本方針、本番、CI変更なし。
