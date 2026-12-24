# 086: 固定容量C++ innovation時間相関診断
2026-12-24 JST。開始main c41f601d3762472ebf8fc38228b17f95fc115249。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、085文書・JSを確認。085 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51507403638 全22ジョブ成功。
## 問い
085の記述統計を固定容量FP32に移し、時刻・座標系の異なる集計を誤って混ぜず、欠測・期限・数値異常を扱えるか。原典: Pébay (2008) SAND2008-6212, DOI https://doi.org/10.2172/1028931 (中心積の逐次更新)、NIST https://www.itl.nist.gov/div898/handbook/eda/section3/eda35c.htm (等間隔自己相関)。本実装は有効隣接ペアのPearson相関で、通常の標本自己相関とは分母と平均が異なる。外部コードのコピーなし。
## 設計
include/clone_innovation_lag.hpp。単一owner。reset(epoch,basis,period_us,tolerance_us)でブロックを指定。basisは物理軸、校正、観測モード、正規化規約を識別するowner管理IDとする。ref/obsはepoch内の一意な撮影時刻(us)を仮定し、frame IDとの対応は上流で確認する。観測時刻は単調増加、共有画像は前obs==次ref。周期許容範囲を固定し、外れるものは棄却、欠測はbreakChainで切る。wrong_blockは集計を変えず鎖を切り、切替時は結果を読んで明示reset。非有限・abs(z)>32・逆順・期間外も鎖を切る。obsのwatermarkは同一ブロックの新しい無効観測でも進むため、上流の時刻検証が必須。breakChain単独はwatermarkを進めないので、欠測通知と順序保証はownerの責務。4096ペアで凍結、次ブロックへの自動跨ぎなし。近定数の分散floor 1e-6（正規化単位）と相関範囲の検査は暫定。rho失敗時出力不変。時刻許容区間内のペアをまとめる記述統計であり、厳密な等間隔や独立性は保証しない。
## ホスト試験（実行済み）
実g++ C++11 -O2 -Wall -Wextra -Werror -ffp-contract=off、さらに -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer で同じ試験成功。独立double二段階batch照合。MT19937 seed 0x53be7a11、f=0,.5,1 各64試行、各5000合成入力、計960000。085と同じ雑音式、周期100000usに0/500/1000us揺らぎ、許容2000us。fullは4096ペアで凍結、gatedはabs(z)>1でbreakChainし5000入力まで集計。比較対象の窓長は異なるので効果の厳密な同窓比較は085を参照。
- 384集計のdouble比較最大絶対差 1.95002229e-6、全て1e-5未満。
- f=1の64試行平均 full -0.495353096、gated -0.180905659。理論 -1/2.0225=-0.494438。
- 初期化、epoch/basis不一致、逆順、非有限、期間外、範囲外、欠測、凍結、定数、近定数、完全負相関、出力不変をassertで確認。
- x86_64ホスト sizeof(Lag)=56B。ヘッダ/試験のGit blob SHAは 10f85c6995b59c0cbc83c5d7a5743355cee49d81 / 56684e2d2c8d45f44279e85d4ae835872b64feca（ローカル試験ファイルと一致）。
- C++標準のnormal_distributionは実装間で系列が同一とは限らない。最大誤差などはホスト実行値。試験のvectorはホスト参照専用。
## 資源
本体は固定容量、主要保持領域54B（8+20+24+2、パディング前）、ホスト56B/軸、3軸複製168B（実機sizeof未測定）。1ペア5主要積、1除算、その他差分・比較。3軸30Hzで450主要積/s、1積加算10cycles仮定の240MHz×2全体比0.0009375%（除算・平方根・ログ・標準化・時刻比較等除外）。追加画像バッファなし。公式 https://docs.m5stack.com/ja/core/AtomS3R-CAM 。4096ペアの連続窓は10Hzで409.6秒のペア間隔、30Hzで136.53秒、欠測で延長。
## 未確認と次
実innovation/Sの物理軸への投影、実画像での誤差相関、上流の一意時刻/frame ID/校正・モード対応、並行worker、ESP32-S3での処理時間/sizeofは未検証。診断器は採否・R・姿勢を変更しない。既存ファームウェアと方針は不変。CIに新規C++回帰を追加したが結果は未確認。ローカルgitのgithub.com DNS解決失敗につきGitHub連携で保存。次は実innovation/S取り出しと軸・時刻契約を調査し、診断専用経路で接続する。
