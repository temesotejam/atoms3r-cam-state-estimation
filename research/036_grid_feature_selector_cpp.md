# 036: C++固定容量特徴選択と部分参照bank
2026-12-22 JST。開始main c85285e49141db6d8ecdcfbcae61c909c579a341。README、AGENTS、PROJECT_POLICY、TINY_NN、research索引、035、JSモデル、sparse_sad、patch_halo_tracker、shared_patch_consumer、frame_reference_gate、回帰・CIを確認。

## 問いと原典
全16点が揃わない画像でも、固定容量の参照bankを世代混在させず利用できるか。035の疎な格子選択をC++11に移植する。Shi & Tomasi, Good Features to Track, CVPR 1994, DOI 10.1109/CVPR.1994.323794: https://publications.ri.cmu.edu/good-features-to-track ; https://docs.opencv.org/3.4.20/d4/d8c/tutorial_py_shi_tomasi.html 。今回の疎勾配・整数rank・格子は独自近似で原著のアフィン追跡ではない。公式機器仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz dual-core、GC0308最大30fps、8MB PSRAM。035の設計・原典の詳細は同記録を参照。

## 実装と契約
include/grid_feature_selector.hpp は160x120 Y8限定、4x4セル、各9候補、候補ごとに16後退差分。最小固有値>=1600（暫定）を整数PSD判定、64bit積、det/traceの整数切捨てrank。JSの実数rankとは1未満の差で順序が変わり得る。tieはraster先着。セルIDをbit位置とし空セルを埋めない。選択結果のsizeofはホストで66B。固定bankは縮小せず追加画像バッファなし。captureGridFeaturesは単一ownerの全clearから開始、選択slotだけ保存、ゼロ点・異常layout・途中失敗で全clearしてfalse。callerはfalse時にFrameReferenceGateの参照を無効化すること。現shared_patch_consumerは依然全16点を要求するため変更していない。次回、同じlease内で旧観測を先に値コピーしてから新しい選択を行い、gateのcapture成功と観測の有効性を別判定する必要がある。2点追跡成功は姿勢観測の採用条件ではない。

## ホスト実行
Git cloneはDNS解決失敗。GitHub connectorで読んだ既存2ヘッダをローカルに再現、git hash-objectでmainのblobに一致 (sparse_sad be00a6f0928957b50ab49b755590ee64267f6f6b; patch_halo_tracker fcf6bb030e0718c5833b08bc5e4a1efcccff66fc)。新規header/testのblobは1c01e1303ebba127a5a1f95c92af6fd4d0698ab1 / 1bc75d2b2bbdd2475a01a5bf3902fc2e35b08c13。g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/grid_feature_selector_host.cpp -o /tmp/grid_feature_selector_host で実行、ASan/UBSan (O1)でも同結果。
- 100乱数画像 x144候補=14,400品質判定を独立double固有値式と比較、rankの丸め込み上下界も確認。乱数画像では16セル全選択。
- stride176、平坦・低コントラスト勾配で0点、離れた2セルに人工テクスチャを置くとmask=0x8001、2点保存。実PatchHaloTrackerで(+1,-1)px並進を2/2追跡、100 SAD候補、誤採用なし（この1ペアのみ）。
- 部分保存失敗、空selection、短いimage、threshold=0を検証。局所bankの無効化のみ。実機・実画像・同期・コア間競合・consumer世代連動は未検証。
- 出力: grid selector PASS eigen checks=14400 partial=2 candidates=100 selection_bytes=66

## 資源試算
144*16=2304勾配組、6912乗算累積/枚。最大144回の64bit除算（品質通過時）。035の仮定30cycles/勾配組、200cycles/候補なら97920cycles=0.408ms/枚、10Hzで2core全体0.204%。実機の64bit除算・PSRAM・キャッシュの時間は未知。2点の今回の実SAD候補100=6400画素比較、16点全成功の800候補=51200比較の1/8。2点で再探索2回を許した最大は (2*50+2*81)*64=16768比較、16点最大71936比較。点が少ない場合も選択コストは固定で、姿勢観測が不足することを明示する。参照bank2496Bは維持し、追加の選択結果はホスト66B（stack/ABI実機未測定）。疎な評価の位相依存と人工テクスチャに有利な試験条件は残る。

## 次回
既存baselineを残し、比較envだけで画像lease内のselectorとvalid-maskをconsumer/gateへ接続する。空selectionの扱い、部分保存失敗、旧観測と新参照の独立、epoch/期限/再シードを統合回帰。選択時間・選択セルmask・採用セル分布を診断。ロバスト相対回転と並進退化、CPU余力probeへ進む。基本方針・既存ファームは変更せず。今回のCI結果は未確認。
