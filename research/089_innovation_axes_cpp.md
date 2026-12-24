# 089: 固定容量FP32物理軸innovation復元
2026-12-24 JST。開始main 929369fa357d75b720ea5fd5f3025353958a0c84。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、087、088、087 JS、実Josephを確認。088 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51534625605 はjobs APIで22/22成功。
## 問い・設計
087の B^T w=a をGram行列を形成せずFP32で解けるか。原典: OpenVINS https://docs.openvins.com/update-compress.html と https://docs.openvins.com/update-null.html 。外部コードのコピーなし、原典commit未固定。既存の白色化Bと同じ観測のゲート前S,zを入力。B^T/scale=QRを2回のmodified Gram-Schmidtで作り、R u=Q^T a、w=u/scale、z_axis=w^T z/sqrt(w^T S w)。軸は観測cameraのローカル接線座標で世界固定軸ではない。scaleはBの最大絶対要素。relative diagonal 1e-5、復元残差norm 1e-4、||w||<=0.2は暫定閾値。部分rankの非観測軸はmaskなし、近似射影で補わない。rank異常、非有限、S非対称、非正分散を棄却。Sの正定値性全体の再検証はしない（有効な088 snapshotを前提）。出力は診断専用で姿勢更新・R・観測ゲートを変更しない。未使用行は読まない。rank閾値は行混合/順序に依存し得るため境界付近の採否不変性は保証しない。
## ホスト試験（実行済み）
g++ C++11 -O2 -Wall -Wextra -Werror -ffp-contract=off、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer。両方成功。mt19937 seed 0x89c03a19、rank1/2/3各2000、計6000条件。既知対角Bの強度10〜1000、独立doubleで生成したPSD+Iの観測共分散、直交行混合、同じ元残差を使用。double解析参照 raw[i]/sqrt(cov[i][i]) と、混合前のFP32結果を照合。
- 観測可能軸12000採用、非観測軸6000棄却（比較対象は別に同数）。
- 最大絶対差: double参照 3.49126572e-6、行混合前FP32 3.4570694e-6。全採用軸で両差2e-5未満。
- 斜めrank1、重複行、弱軸、rank0、NaN、負分散の追加棄却と正常rank1をassert。sizeof(InnovationAxes)=16B (x86_64)。
- ホスト実行したファイルのblob SHA: header e4621e3707c39779b5049a2b0a2602cffdab7388、test 891435860af1e6e8ea6b29b43509b34df946284c。標準乱数分布は処理系間で完全同一とは限らない。
試験は座標軸に沿った特異方向と直交行混合を主に検証し、任意の斜め部分rank、強いS条件数、実観測の分布、しきい値境界の詳細比較は未実施。FP32とdoubleの差は無次元innovationであり姿勢角精度ではない。
## 資源
Q,R各36B、vまたはw 12B（非同時）、出力16B、088 snapshot56B、主要領域合計100B（snapshot込みでは156B: Q/R 72+v/w 12+出力16+snapshot56=156。別々にv,w領域を数える保守値168B）。実stack/アラインメント・既存Bは別。追加画像バッファ0、動的確保なし。rank3で主要乗算概算最大162回/画像（MGS2 36、norm9、三角solve9、残差27とnorm9、w norm/分子18、分散の二重積54）、除算最大66回、平方根6回。30Hzで4860主要乗算/s、10cycles/乗算と仮定、240MHz×2に対して0.010125%（除算・平方根・比較・転送・ログ除外）。公式 https://docs.m5stack.com/en/core/AtomS3R-CAM 。実機負荷ではない。
## 次
同一観測の実Joseph snapshotとBの照合をtest-onlyで接続、086 Lagの軸別欠測とゲート前集計、epoch/ticket契約、長時間雑音付き3D NEES/NIS、実画像worker接続。今回は独立ヘッダとhost回帰のみで既存製品経路未接続、基本方針不変。ローカルGitはDNS失敗のためGitHub連携で保存。新CIと実機は未確認。
