# 063: 固定容量C++視覚QR残差tail
2026-12-23 JST。開始main 6d44f7dfe12649427cd084555ff6bd861dd4798a。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、062、QR実装、時刻付きcandidate、既存QR host試験、CIを確認。実機未接続。

## 問いと原典
062の診断統計量を実際の単精度Givens QRから取得できるか。OpenVINSの https://docs.openvins.com/update-compress.html と https://docs.openvins.com/update-null.html を再確認（上流コミット未固定、コード移植なし）。ハードウェア公称値 https://docs.m5stack.com/ja/core/AtomS3R-CAM 。

## 実装と契約
include/visual_information_qr.hpp の結果に tailSsq, tailDof を追加。並進rank=3確定後、m行、回転rank rについて、T=sum(a[i][6]^2,i=3+r..m-1)、df=m-3-r。候補rank1..3に加えrank0も診断可能。df=0は検定不能、invalid/translationDegenerateの初期値0は有効な観測でない。既存rank閾値・圧縮行・観測採否は変更しない。時刻付きcandidateが内包する結果に値は保持されるがログ・NIS・融合ゲートは未接続。全入力絶対値1e6以下、理想直交変換で残差エネルギーは最大32e12、FP32上限より十分小さい。非有限tailも棄却。

## ホスト試験（実行済み）
tests/visual_qr_tail_host.cpp、seed63001。既知直交座標で並進3列、回転rank0..3、既知残差を作り、独立double行回転を適用しFP32へ丸める。m=6..32、各rank各50、5400条件。全条件のrank/status/df/残差比較成功。最大絶対残差エネルギー差3.72722e-06（角度誤差ではない）。境界5件（弱列切捨て、df0、並進退化、Inf、上限残差）成功。g++ -std=c++11 -O2 -Wall -Wextra -Werror -ffp-contract=off と -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -ffp-contract=off で実行成功。元ヘッダはmain取得内容をローカル再構成し、変更後のgit hash-objectが保存blobと一致: header 2b2308c080c7b4ac2bdff03e0fdc975e3f7c870a、test b6c7f2d9d701ffd98e0f95379ba0e3a85a3ceb19。CI追加commit fe17dff5cdece7fe0c589f4e2a1901932b4c4e20。既存全回帰・新規CI結果・ESP32ビルドはこの時点で未確認。

## 反例
回転強列10、別軸弱列1e-6、弱列方向の残差2なら既存閾値でrank1、T=4、df=2。数学的にはrank2で係数2e6を許せば残差を説明できる。したがってtailは切捨てモデルの残差であり、任意の数値rank条件で厳密なchi-squareとは限らない。画像の共通奥行き誤差、画素量子化、選択・共有フレーム相関も未校正。ゲートの有効化は保留。

## 資源
ホストsizeof scratch/result=896/68 B（旧result 60 B、+8 B）。追加画像0、動的確保なし。追加平方積算最大28回（候補rank>=1）、rank0では29回。仮定1000cycle/観測なら240MHz片コア4.17us、2コア全体10Hz 0.00208%、30Hz 0.00625%。実測CPU/ESP32 ABI/stackは未確認。DNSでローカルgit接続不能、GitHub連携で保存。基本方針不変。

次回: 新CI確認、時刻付きQR診断へのtail/dfログ追加とログ契約、clone時刻契約・共分散reset/Joseph/PSD検証。実機で閾値校正するまで棄却条件へは採用しない。
