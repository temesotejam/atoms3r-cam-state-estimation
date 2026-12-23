# 080: clone限定射影のFP32安定性とrank棄却
2026-12-24 JST。開始main 0e037898b33b0cf607d9d750eedc6687549f6f6f。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、079記録・JSを確認。079 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51451100197 は全22ジョブ success（個別ログ未取得）。

## 問いと方法
079の Hc' = Hc - Hc Nc (Nc^T Nc)^-1 Nc^T をFP32で計算するとき、悪条件のGram行列が不正な補正を生まないか。Nc は6×3、Hcは3×6とする。Ncの列空間を直交基底Q (6×3)で表現できれば Hc'=Hc(I-QQ^T) と等価。今回は固定3列の二回再直交化 modified Gram-Schmidt (MGS2) と、正pivotのみを検査するGram+Cholesky solveを比較。LAPACK https://www.netlib.org/lapack/explore-html/d0/da1/group__geqrf_ga01418ec8a343078109cde4febb6cda7d.html は直交QRの原典実装資料（Householder方式。本コードは移植ではない）。観測可能性の背景は https://docs.openvins.com/fej.html 。FEJそのものの実装ではない。

Ncを最大絶対成分でスケール。MGS2は列ごとに先行直交基底への射影を二回除去し、残存ノルムをそれまでの最大残存ノルムと比較。比が1e-4以下なら全観測を棄却する候補。これは順序依存の簡易rank指標であり、条件数の厳密な上界ではない。Hcの各行は直交基底への成分を順に除去。現在姿勢・bias列は変更しない。未検証の小行列だけを独立評価する。

## 実行済み合成試験
tests/clone_gauge_fp32_projection.js（コミット17d7dd38ae516d29c82bfae11a514adab8716c82）。V8上でMath.froundによる積・加減算・除算・平方根のFP32丸めを模擬（FMAなし）。seed 0xa017c032、2703 checks PASS。2,100のストレス条件は既知直交基底Uに上三角混合行列 [[1,1,1],[0,e,0],[0,0,e]] を乗じ、全体尺度を1e-12/1/1e12で変化。eは条件数そのものではない。600のgauge-like条件は二つの独立3×3直交行列を縦積みして成分に最大0.003の摂動（079の補正規模を参考にした仮定。実際の輸送履歴ではない）。零・NaN・Inf基底3件も検査。

指標: normalized residual = ||Hout Nc||F / (||Hin||F ||Nc||F)。相対射影誤差 = ||Hout-Href||F / ||Hin||F。ストレス参照は丸め前の既知Uに基づくdouble射影（FP32入力丸めに起因する部分空間変化を含む）。e=0ではU全体への射影はrank3要求から見た比較値であり、実際のrank1射影の真値ではない。gauge-like参照は丸め済み入力からdouble MGS2を構成。以下は採用条件内の最大値であり、棄却件数は別掲。

| 条件 | MGS2採用/300 | Gram採用/300 | MGS2最大相対誤差 | Gram最大相対誤差 |
|---|---:|---:|---:|---:|
| e=1 | 300 | 300 | 1.72e-7 | 4.78e-7 |
| e=.1 | 300 | 300 | 6.96e-7 | 3.06e-5 |
| e=.01 | 300 | 300 | 6.96e-6 | 2.74e-3 |
| e=.001 | 300 | 300 | 8.02e-5 | 1.49 |
| e=.0001 | 70 | 30 | 1.08e-3 | 1.73e6 |
| e=.00001 | 0 | 33 | — | 1.94e4 |
| e=0 | 0 | 3 | — | rank誤採用 |
| gauge-like (600) | 600 | 600 | 1.78e-7 | 1.94e-7 |

gauge-likeで最大normalized residual は MGS2 1.00e-7、Gram 1.10e-7。e=.001ではMGS2 1.36e-7、Gram 5.90e-4。厳しい条件ではGram正pivotだけでは不十分。これは適切な条件数検査付きGramまで否定する結果ではない。MGS2も閾値近傍で0.108%の射影差を受理しており、rank検査に加え基底直交性・変更量・有限なH・輸送gauge健全性の検査が必要。絶対残差の小ささだけで正しい部分空間射影を保証できない。

## 資源の理論比較
3列MGS2では列間3組×2pass×(6内積MAC+6射影MAC)=72、3列ノルム18、3行×3基底×(6+6)=108、合計198主要MAC/画像（079のGram積162 MAC＋分解/solveとは別）。3平方根、36除算（18 scale/18 normalize、逆数再利用は未検証）。固定Q 72B、候補H 72B、少量スカラー（in-placeでQへ書けば別のNcコピー不要、元Nc保持）。Nの144Bと画像バッファは既存。30Hzでは5,940 MAC/s、10cycles/MAC仮定で240MHz×2コア合計0.012375%（平方根・除算・ゲート・転送・IMU輸送を含まない）。Gram経路より速いとは実測なしに断定しない。公称仕様 https://docs.m5stack.com/ja/core/AtomS3R-CAM 。今回の製品コード追加CPU/RAMは0。

## 結論と次
通常に近い基底では両方式とも高精度。異常基底への耐性からMGS2を候補とし、既存方式は残す。今回のrank閾値は暫定で採用判断ではない。実C++への実装・CIへの追加・実際の輸送基底での分布・ノイズ付きobservable-space NEES/NIS・FEJ比較・実機CPU/RAM/精度は未検証。次は実輸送の統計的整合性を優先し、その後C++固定容量化と画像worker接続。基本方針・ファームウェアは変更しない。
