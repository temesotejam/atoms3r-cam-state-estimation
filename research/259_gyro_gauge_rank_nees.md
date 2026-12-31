# 259: 特異な商座標共分散のrank-aware NEES
2027-01-01 JST / 開始main 6f971e88e8eab332d07440db8514ebb2b82e00ac

## 問い
基本4文書、研究索引、#257/#258本文と試験コードを確認。#257のzero-lag昇格では相対回転3成分の分散が厳密にゼロになるため、#258の8自由度固定Choleskyを直接接続すると特異共分散で破綻する。今回は閉ループ接続前に、数値rankと構造rankを分離する診断を選択した。本番変更なし。

## 方法
#258の商座標共分散をP8、誤差をe8とする。単位混在を避けるため固定D=diag(0.03,0.03,0.03,0.005,0.005,0.005,0.04,0.04)（角度rad・bias rad/sの試験用尺度）でA=D^-1 P8 D^-1、x=D^-1 e8。Dは観測データ依存でなく、実機閾値ではない。対称Jacobi固有分解A=V diag(l) V^T、tau=max(abs(l))*rtol。rtol=1e-12 (FP64)、1e-6 (FP32格納模擬)。l<-tauならinvalid_psd、l>tauの個数が構造上の期待rankと異なればrank_unresolved、どちらもNEESを返さない。負の微小固有値をゼロ扱いするのは診断の許容でありPSD保証ではない。
有効方向でNEES=sum((v_j^T x)^2/l_j)、ゼロ方向の誤差normも別に検査する。閾値1e-6*(1+||x||)は合成試験の例であり実データの量子化/真値誤差に対して校正が必要。rank=0では確率的自由度なしと報告し、NEES=0を整合性の成功としない。正しいrank rのガウス分布ならNEESはchi-square(r)。擬似逆のみでは零分散方向の矛盾が見えない。小さい正分散を無条件に零扱いすると過信を隠す。期待rankはzero-lag等の構造契約から取得する設計で、実履歴で未実装。rankが一致しても弱方向の精度保証にはならない。

## 合成試験
8次元、対角zero-lag clone模擬（rank5）・DCT直交基底で回転したrank5・全rank・弱正分散1e-4/1e-8・負固有値-1e-3・全零。各FP64/FP32格納、正常ケース4096標本、固定seed 0x12345678、生成した正規zの平方和を独立oracleにする。FP32はPの格納のみMath.fround、固有分解と評価はV8 double。既知生成分布の自己診断であり閉ループの整合性ではない。

|条件|格納|数値rank|状態|平均NEES|95%上側超過率|oracle最大絶対差|
|---|---|---:|---|---:|---:|---:|
|zero|FP64|0|ok|—|—%|—|
|zero|FP32|0|ok|—|—%|—|
|clone|FP64|5|ok|4.986148|5.053711%|7.105427e-15|
|clone|FP32|5|ok|4.986148|5.053711%|5.747264e-7|
|dense5|FP64|5|ok|4.986148|5.053711%|2.131628e-14|
|dense5|FP32|5|ok|4.986148|5.053711%|4.313301e-7|
|full|FP64|8|ok|8.028910|6.030273%|3.552714e-14|
|full|FP32|8|ok|8.028911|6.030273%|0.000005705059|
|weak4|FP64|8|ok|8.028910|6.030273%|1.189271e-11|
|weak4|FP32|8|ok|8.028724|6.030273%|0.002258337|
|weak8|FP64|8|ok|8.028910|6.030273%|5.975295e-8|
|weak8|FP32|7|rank_unresolved|—|—%|—|
|negative|FP64|7|invalid_psd|—|—%|—|
|negative|FP32|7|invalid_psd|—|—%|—|

V8で 45056 標本（rank0の零標本を含む）、null方向に0.01の正規化誤差を注入した6反例、全assert PASS。反例では擬似逆NEESはほぼ0だがnull_violationで検出。FP32弱分散1e-8ではrankを7と誤認し得るため、期待8と不一致として評価保留。FP64では8を保持。条件は共通乱数であり合算して独立統計としない。

## 資源
診断限定、本番追加演算/永続RAM/画像0。8x8のAとVをdense floatで保持する仮定では512B、固有値・誤差ベクトル64B、合計576B（入力P/stack等別）。最大32 sweep、28 pair/sweep、上限896回のJacobi回転、今回の最大139回。各回に三角関数とO(8)更新を要するため1kHz本番へ入れない。CPU時間・純FP32・ESP32は未測定。ホスト診断または低頻度検査を候補とする。240MHz×2は公称。

## 原典
- https://docs.openvins.com/eval-metrics.html (NEES)
- https://docs.scipy.org/doc/scipy/reference/generated/scipy.linalg.pinvh.html (固有値閾値による数値rank。SciPyの実装は移植せず)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (公称)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/6f971e88e8eab332d07440db8514ebb2b82e00ac/tests/gyro_gauge_quotient_nees.js

## 次
#257閉ループに#258商座標と本診断を接続し、zero-lag/非zero-lagで構造rankを確認。初期yawずれ/tilt/bias抽選、実際の過程雑音と一致する生成分布、独立seed、固定時刻NEES。誤差符号・座標契約確認。1kHz/並進外乱、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合。Node CLI/CI/実機未検証。基本方針と本番ファームウェアは変更しない。
