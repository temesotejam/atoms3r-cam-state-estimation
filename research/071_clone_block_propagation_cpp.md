# 071: 固定容量C++ cloneブロック伝播
2026-12-23 JST。開始main bd05985e816c586d3ef1ca331a5cd5277ecfda61。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、070、clone_lifecycle.hpp、clone_joseph_update.hpp、070のJSモデル、CIを確認。070 push CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51341686435 は22/22 job success（069のコードも含むが069単独runはAPIで0件）。実機未接続。

## 問い・原典
070で検証した疎な伝播を、実際の固定容量C++11部品にし、過去姿勢の相関と失敗時の旧Pを保てるか。OpenVINS https://docs.openvins.com/propagation 、https://docs.openvins.com/propagation_analytical.html 、そのソース https://github.com/rpng/open_vins/blob/master/docs/propagation-analytical.dox を今回再確認（上流SHA未固定、コード移植なし）。右誤差の規約は070およびSolà https://arxiv.org/abs/1711.02508 。ハードウェア公称値 https://docs.m5stack.com/en/core/AtomS3R-CAM 。

## 実装
include/clone_block_propagation.hpp。右誤差 Rtrue=R Exp(e)、bias誤差 true-estimate。一定補正角速度、phi=omega dt、A=Exp(-phi)、B=-dt Jr(phi)。小角の係数は級数を使用。dt>0かつ<=0.1s、|phi|<=1radを暫定入力範囲とし、それ以外は拒否（長時間欠測を無条件に分割してよいという意味ではない）。Qはcallerの離散6x6 PSD雑音。物理Q生成は未実装。
W=[A B]P[0:6,:] を旧Pから計算、theta対角ブロックとbias対角ブロックの上三角をstaging、theta-biasへのQ加算もstaging。有限性と負の対角を確認後、対称にcommitする。clone-cloneとbias-cloneは不変。6/9/12 active状態のみ処理、inactive=0を要求。入力の有限・厳密対称・非負対角を検査するが、PSDの完全検査はしない。PとQはcallerがPSDを保証し、scratchは単一ownerで扱う。拒否時Pは不変。nominal姿勢更新とのatomic transactionや時刻検査はcaller側の今後の課題。

## ホスト検証
tests/clone_block_propagation_host.cpp、seed71001、各状態数100系列×30step、計9000step。dt 1–10ms、omega各軸±10rad/s、初期clone完全相関、合成Gram Q。遷移係数を独立double 14項の行列指数級数と積分で比較。共分散は同じFP32遷移係数を使う独立dense double参照で局所・累積比較。全12x12要素の有限・対称・inactive zero・凍結blockを確認。ゼロrate、dt範囲外、不正n、非対称Q、overflow、NaNの境界ケースを検査（不正伝播4ケースでPのmemcmp不変）。
ホストg++ 14.2.0、C++11 -O2 -Wall -Wextra -Werror -ffp-contract=off、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie、両方実行成功:
```
steps=9000 maxLocal=1.80662559e-07 maxAccum=5.67403445e-07 maxF=5.70565252e-08 sizes=576/192/72/144
```
maxLocal/AccumはFrobenius相対差、maxFは遷移係数最大絶対差。実姿勢精度ではない。ローカルgitはDNS失敗のため、取得した既存CloneCovarianceの同一定義のみの最小ヘッダでホスト実行。新規2ソースのローカルgit hash-objectとGitHub blob SHAは一致（header e2b5dad85a6fd6177472cdb54abe0b1254498877、test d99cb4e0388775efce333ae38dfd975182a2c1d2）。完全な既存ヘッダとのビルドは今回追加のCIで確認する。30stepまでの合成試験であり長時間PSD、実際のQ、強条件数、極限角速度、実機データは未検証。

## 資源
ホストsizeof: P576B、scratch192B、F72B、Q144B（合計984B、既存Pを含む）。局所変数/ABI/stackは別途測定。動的確保なし、画像バッファ追加なし。主要行列積18n+36 MAC、6/9/12状態144/198/252、密行列2n^3は432/1458/3456。最大92.71%削減は演算数の理論値、全体速度の実測ではない。入力検査（P上三角78、Q21、F18要素）、Q加算、三角関数、コピーは別。仮に10,000cycle/stepなら240MHz片コア41.67us、2コア全体200Hz 0.4167%、400Hz 0.8333%、1kHz 2.0833%。実機実行時間・余力は未計測。既存ファームウェア・基本方針は変更せず、host CIのみ追加。

## 次回
071 CI確認。連続gyro白色雑音・bias random walkの物理Q離散化（ゼロrate厳密式、回転中のPSDを保つ積分、独立double参照、誤差と演算量）。D/C immutable snapshot、nominal transaction、worker回収、実機診断も継続する。
