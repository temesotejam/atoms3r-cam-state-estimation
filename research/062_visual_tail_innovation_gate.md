# 062: 視覚QRの残差tailとinnovation gateの分離
2026-12-23 JST。開始main 863f7478ad37b7f3efcea57d93f5418d05c65de6。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、058/060/061、visual_information_qr.hpp、timed_visual_candidate.hppを確認。061索引commitのpush workflowは0件（CI変更なし）。実機未接続。

## 問い・原典
QR圧縮で捨てている観測不整合を、小さい計算量で回復できるか。
- https://docs.openvins.com/update-null.html (零空間射影)
- https://docs.openvins.com/update-compress.html (QR観測圧縮)
- https://www.itl.nist.gov/div898/handbook/eda/section3/eda3666.htm (カイ二乗分布の定義)
- https://itl.nist.gov/div898/handbook/eda/section3/eda3674.htm (上側臨界値)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)
上流コミット未固定、外部コード移植なし。臨界値はホストSciPy chi2.ppfで数値取得（6桁丸め）。

## コード監査・提案
現compressVisualRowsは白色化済みm行[並進3, 回転3, 残差1]を破壊的QRし、並進rank=3が成立した場合だけ回転rank rを圧縮して返す。scratchの列6の行3+r以降には、回転で説明できない残差が残っているが、現resultは返さない。厳密rank r、固定ヤコビアン、独立白色Gaussian、事前状態と画像雑音の独立を仮定する場合、tail T=sum_{i=3+r}^{m-1} a[i][6]^2 は自由度d=m-3-rのchi-square。並進除去で捨てた先頭3行は含めない。観測innovation v とS=H P H^T+I_rによる NIS=v^T S^-1 v は自由度r。TとNISは独立、合計は自由度m-3。数値rank切り捨ての弱い行に信号が残る場合は厳密なchi-squareではない。微小でも予測誤差・共通奥行き違反・選択バイアス・共有フレーム相関・画素量子化の未校正は別途評価する必要がある。

比較: NIS単独95%点、tail単独95%点、split (それぞれ97.5%点を超えれば棄却)、joint (T+NISの95%点)。splitの理想全体誤棄却率は1-0.975^2=4.9375%、各5%をORすると9.75%。jointは分散した不整合に有利になり得るが、低次元の方向性異常が高自由度tailに埋もれる場合がある。閾値は暫定比較用で実機採用しない。

## 合成ホスト試験
tests/visual_tail_gate_model.js、seed62001、m=20/32、rank=1/2/3、各条件10000組の正規雑音。圧縮後の座標で直接生成、innovation分散[5,2,1.25]、tail分散1。正常、tailの先頭4成分へ各+4、innovationの第一成分へ+8の3条件を同じ雑音で比較。180000条件評価、180042 checks PASS（JSランタイム）。実際のQR演算や画像、FP32の試験ではない。テストcommit d4b33cbb8eb72fd34531dfe37ee501dd67562bf8、blob c28ca995236157fc4a8deb271380e5392e723f05、main再取得一致。

|m/r|正常split棄却%|tail異常 NIS / split %|aligned異常 tail / split / joint %|
|---|---:|---:|---:|
|20/1|4.85|4.89 / 100|5.44 / 91.51 / 56.04|
|20/2|4.80|4.91 / 100|4.92 / 85.07 / 55.37|
|20/3|5.39|5.02 / 99.99|5.37 / 80.14 / 55.95|
|32/1|5.11|4.93 / 99.91|5.06 / 91.42 / 44.29|
|32/2|5.05|5.38 / 99.95|5.05 / 85.14 / 44.14|
|32/3|4.91|4.71 / 99.90|5.25 / 79.97 / 43.38|

正常時4.80–5.39%のsplit棄却。NISは完全に直交した異常を検知できず、tailは回転行内の異常を検知できない。両方を記録すべき。今回の強い異常は検出能力の説明用で実環境の誤対応分布ではない。正しい事前分布の下でも回転方向と一致する外乱を必ず検知できるわけではない。

## 資源と次回
既存scratch 896Bを再利用。rank1..3、m<=32ならtailの平方積算最大28回、追加画像0B、結果のtail float 4B + df unsigned 4B（ABI未検証）。rank0を診断する場合29回。閾値表は最大rank3とdf1..29の共有表30 float=120B程度（実装方針により異なる）。NISは既に計算するSの最大3行Cholesky solveを再利用、逆行列不要。仮にtail集計・表参照を1000cycle/観測とすると片コア4.17us、10Hzで全体0.00208%、30Hzで0.00625%。NIS行列積・既存QR等は含まない。実機実測ではない。
次回: QR結果へtail/dfを追加する固定容量C++の診断比較、実QRと独立残差の一致・rank近似・NaN/overflowの検証。clone時刻契約、共分散reset/Joseph/PSD検証は未実施で継続。既存ファーム・CI・基本方針は未変更。Node CLI別実行、ESP32ビルド、実画像・実機CPU/RAM/精度は未確認。
