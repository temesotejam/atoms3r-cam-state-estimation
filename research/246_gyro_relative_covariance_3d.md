# 246: 3D相対誤差座標による弱方向innovationの安定化
2026-12-31 JST / 開始main 4dedc05e3d8afaf929723c180faab30904e196ec
README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#061/#078/#245、現行clone_block_propagation.hpp / clone_joseph_update.hppを確認。#245 push workflow照会0件、CI成功は未確認。#245の単軸反例を非可換3D回転・軸間相関へ拡張。既存#061の相対観測ヤコビアンの再導出自体を新成果としない。

## 座標と観測
R_i: body→world、右誤差 R_true=R Exp(e)。参照c固定、現在o、M=R_o^T R_c。相対誤差 d=e_o-M e_c（単純な差ではない）。A=Exp(-phi)、B=-dt Jr(phi)、e_o'=A e_o+B e_b+w、M'=A M。従って d'=A d+B e_b+w。バイアスと参照の相関も保持でき、初回の同時刻cloneでは d=0、P_ddとdのcrossを直接0初期化（格納済み絶対Pの減算ではない）。参照は固定、途中観測なし。相対回転観測は#061の規約に従い、camera外部回転Ccam、Bvis白色化行に対して residual=-Bvis Ccam d。試験ではCcam=I、正符号の3軸観測を採用（残差符号も整合させ、共分散/NISは不変）。共通左回転に由来する局所誤差 e_o=M e_c は消える。重力・磁気・時間輸送・有限注入後のgauge保証とは異なる。

## 再現試験
tests/gyro_relative_covariance_3d.js, commit ff6873547b297a174de8206c99533546943fb3a0, blob 339bb76c5f1e619e7e6f31e0ddeb55e0ff7cb381。V8 Math.froundで各積・累積・格納・Cholesky/forward solveを丸める（FMAなし）。係数A/B/Q/M生成はdouble。200/1000Hz、10/50/100ms、初期共通姿勢分散スケール1e-4/.01/1、gyro離散雑音強度スケール0/1e-12/1e-8/1e-5、静止/2種の決定論的時変3D運動（最大各軸24/16/10rad/s）、相関したSPD初期姿勢/バイアス/gyro雑音、bias RWはgyro強度の.01倍、初期bias分散は.1倍。Qは離散独立block仮定（厳密連続雑音積分ではない）。同じF/Qで相対double、絶対double、相対FP32、絶対FP32を伝播。Mはdouble累積、観測HをFP32丸め。観測分散R=1e-12/1e-8/1e-4、3軸同一R、真のNISが3/10となる各1入力、暫定gate7.815。観測分散等は数値ストレス条件であり実測ではない。

216条件・6912 IMU steps、648 innovation行列・1296ゲート入力。assert全PASS。double絶対対相対の最大V絶対Frobenius差1.5214e-14。相対FP32は正のVの最大相対Frobenius誤差9.6979e-7、ゼロ雑音時V=0を厳密に維持。単純差のgauge残差最大1.31246、正しいHの代数的残差0（同じMを使用、独立物理gauge輸送試験ではない）。

|項目|絶対FP32|相対FP32|
|---|---:|---:|
|正のVで非正対角を含む条件（162中）|91|0|
|負対角を含む条件（216中）|80|0|
|SのCholesky失敗（648中）|144|0|
|ゲート不一致（1296中）|196|0|
|S最大相対Frobenius誤差|1.2814e6|9.1674e-7|

絶対方式は非PD時に棄却とみなす。最大相対誤差は微小R・大きな共通分散を含むストレス結果。現行Josephヘッダとは対称化順などが異なる独立モデルであり、実ヘッダの失敗率ではない。Node CLI別実行なし。姿勢精度/NEES/観測更新全体は未検証。

## clone/更新境界と資源
遅延12状態候補を [d_current,b,e_c,d_obs] とする。観測時刻にd_obs=d_currentをコピーし、それ以降はd_obs固定。観測Hはd_obsの3列のみ（外部回転/白色化を含む）。参照切替・観測注入後に座標を更新しなければならない。旧・新Mを使う線形resetでは G_rel=T_new G_abs T_old^{-1}、対応ブロック d_i'=J_i d_i+(J_i M_i_old-M_i_new J_c)e_c（J_i=Jr(注入角)、一次誤差）。これは#078の非零注入gauge輸送課題を解決したと主張しない。特にcross係数の差と大きな共通分散による再汚染を次に検査する。参照切替/重力補正・フルJoseph・実時間契約も未検証。

9/12状態の密FP32 Pは324/576Bで不変。Mを明示保持する場合1姿勢対36B、12状態2対72B（既存名目回転を再利用できれば不要）。既存の疎F構造が同じなので主要伝播MAC数は9状態198、12状態252のまま（3*n*6+6*6、Q加算・検査・管理別）。Mを毎tick別途更新するなら27 MAC/tick、1kHz 27000 MAC/s。仮に1 MAC=1cycleで240MHz 2コア合計0.005625ポイント（理論、実測ではない）。今回の追加本番RAM/CPU/画像バッファ0。名目姿勢・相対回転の既存演算との共有を優先し、数値ストレス改善だけで座標全面置換を決定しない。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà 2017、公開abstract/右誤差・resetの参考)
- https://docs.openvins.com/fej.html (既存#061/#078のFEJ参照、今回の導出と規約は異なる)
- https://docs.m5stack.switch-science.com/en/core/AtomS3R%20Cam (公式資料の240MHz dual core、GC0308最大30fps、V1BのBMM150削除を再確認)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4dedc05e3d8afaf929723c180faab30904e196ec/include/clone_block_propagation.hpp (blob e2b5dad85a6fd6177472cdb54abe0b1254498877)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4dedc05e3d8afaf929723c180faab30904e196ec/include/clone_joseph_update.hpp (blob 3ce19512317ee7b150ca07fc89416361656a25ee)
外部コード移植なし。

## 次
12状態の遅延clone・非零注入後resetで弱分散の維持と輸送gaugeを独立double参照で検証。実C++ Joseph接続前に観測/参照切替の契約を確定。#242 atomic D/F取得・cache stage、#243/#244 C++、cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針・本番・CI変更なし。
