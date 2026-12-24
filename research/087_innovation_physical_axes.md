# 087: QR圧縮innovationの物理軸復元と診断接続契約
2026-12-24 JST。開始main f331cfb657c2f784889443f7c97215ae01637128。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、086、clone_joseph_update.hpp、clone_visual_commit.hpp、clone_visual_jacobian.hpp、visual_information_qr.hpp、timed_visual_candidate.hppを確認。086 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51516903194 全22ジョブ成功（jobs API確認）。
## 問いと原典
同じ物理軸のinnovationをQRの行順・符号・部分rankに依存せず取り出せるか。原典: OpenVINS measurement compression https://docs.openvins.com/update-compress.html 、nullspace projection https://docs.openvins.com/update-null.html 、カメラ観測 https://docs.openvins.com/update-feat.html 。既存コードの規約を優先し、外部コードのコピーなし。外部原典のコミットは今回未固定。
## 導出と実装契約
row=[B_x,B_y,B_z,rhs]、r<=3、Bは白色化された観測cameraの左回転誤差に対する行列。Dはref camera→obs camera、CはIMU→camera。現行H=[B D C, -B C]、z=rhs、S=I+H P_clone H^T (Josephの対称化前の数学式)。物理軸a（単位ベクトル、同一観測camera接線座標規約）に対し B^T w=a を満たすwが存在する場合のみ z_a=w^T z/sqrt(w^T S w)。分子はrad、分母もrad、結果は無次元。r<3ではaがBの行空間に含まれなければ欠測。正規化してaを勝手に行空間へ射影しない。行変換B'=O B,z'=O z,S'=O S O^T (直交O)に対して不変。全rankでw=B^{-T}a、部分rankでw=(BB^T)^{-1}Ba（存在条件別チェック）。Gramは条件数を二乗するのでdouble参照専用、FP32実装はQR/三角solveまたは直交基底を候補とし別回帰する。今回の残差閾値1e-8、Gram pivot相対1e-12、||w||<=0.2 rad（白色雑音増幅の上限）は実験用で採用未決定。軸に対する実測精度を示さない。
現行JosephはSを内部でCholesky化しNISゲート前に計算、outはaccepted時のみ書き込む。従ってaccepted out.nisを時系列診断に流用すると085の選択バイアスを生む。候補: 任意の診断sinkへ実際のH/zから計算した対称S（Choleskyで消す前）とrank,zをコピーし、NIS判定前に有効化。無効/期限切れ/未match/幾何棄却は別ステータスで鎖を切る。診断エラーは補正経路へ逆流させない。射影Hを導入する場合は実際に使うHからSを計算、元Bによる物理軸の意味は「元観測の線形結合」であり厳密な物理誤差への感度は射影で変わるため別basis/診断モードとする。QRのrow順や符号でbasisを変更しない。epoch/ticketのrefSeq,seq,refStamp,stamp,cal,revisionをownerで照合し、同一camera規約・校正・白色化・ゲート前/後モード・周期を集計blockとして識別。revisionは照合用であり各正常補正で集計をresetする理由ではない。時刻とseqの一意対応を保証し、欠測でbreakChain。世界固定軸ではなく観測cameraのローカル接線軸であることを明記。実innovationは推定誤差・追跡選択・時刻誤差も含むため測定Rや独立性の直接推定ではない。
## ホスト試験（実行済み、V8倍精度）
tests/clone_innovation_axes.js。xorshift32 seed 0x87c03a19、rank1/2/3各600条件、回転D/C、相関のあるPSD P、Bのスケール10〜1000、任意の直交行混合。独立既知因子から得るwと物理軸共分散による参照比較。rank1はx、rank2はxy平面、rank3は全軸。斜めrank1、弱軸、重複行、非観測軸の反例も検査。
- 9006 checks PASS、1800条件、3600軸採用、1800軸棄却。
- 独立参照との差最大 1.36113343e-13、行混合による差最大 3.27293748e-13。
- 10000入力の共有フレーム差分のlag1: 元 -0.51837698、QR行符号を交互反転した生残差 0.51837494、軸復元 -0.51837698。符号が逆に見える具体例。合成入力で実画像・FP32・EKF連続実行ではない。
## 資源（設計概算）
S,z,rankのsnapshot 52B（9+3 float, unsigned）、既存Bを参照、Gram/L 各36B、wと一時3ベクトル36Bなら主要追加作業領域160B（snapshot含む、stack/padding/owner metadata別）。Gram 18 MAC、Cholesky内積4以下、3軸三角solve 18、B^T w残差27、S w 27、分子/分散/増幅ノルム各9で主要121 MAC/画像以下（Ba形成の27を加えると148、既存S形成再利用仮定、平方根・除算・比較・コピー除外）。30Hzで4440 MAC/s、10 cycles/MAC、240MHz×2で全体比0.00925%の部分試算。1コア比0.0185%。画像バッファ追加なし。公式 https://docs.m5stack.com/en/core/AtomS3R-CAM 。実機測定ではない。
## 次
実Josephのゲート前診断snapshotを任意出力として追加し既存経路と同一結果・棄却不変を検証、FP32物理軸復元の安定解法比較、086 Lagへのtest-only接続、実画像・長時間NEES/NIS・worker連携。今回は本体コード/基本方針/CI変更なし、Node CLI未確認（V8で同一関数を実行）、実機未接続。READMEの現状欄は古いが今回は進捗索引のみ更新。
