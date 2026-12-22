# 035: 空間分布付き疎な特徴選択と可変点数
2026-12-22 JST。開始main a6eac7d4bec722766a15a89f9aa1365b2ef76b79。README、AGENTS、PROJECT_POLICY、TINY_NN、research索引、034、shared_patch_consumer、patch_halo_tracker、sparse_sad、camera_diagnosticを確認。

## 問いと原典
固定16点の低テクスチャ失敗を、全画素コーナーマップなしで減らせるか。
- 034 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50942462269 : 11/11 jobs completed/success、新env imu-camera-y8-patch-taskを含む。実機動作の証拠ではない。
- Shi & Tomasi, Good Features to Track, CVPR 1994, DOI 10.1109/CVPR.1994.323794: https://publications.ri.cmu.edu/good-features-to-track ; 著者の技術報告 https://ecommons.cornell.edu/entities/publication/734ceca8-810a-4cfc-8f2d-6cca5a603632 。勾配行列の最小固有値を品質指標とする考え方を参照。今回の疎サンプリングは独自近似で、原著のアフィン追跡の実装ではない。
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz dual-core、8MB PSRAM、GC0308最大30fps（公称）。
- 既存SAD https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a6eac7d4bec722766a15a89f9aa1365b2ef76b79/include/sparse_sad.hpp : x/yの絶対差和だけでは斜め一次勾配を排除できない。探索の差分・境界ゲートは維持。

## モデル
160x120 Y8、4x4 cell、各9候補（8x8 top-left）、各候補16組の後退差分。A=sum gx², B=sum gx*gy, C=sum gy²。最小固有値>=Tを A>=T && C>=T && (A-T)(C-T)>=B² と等価に判定。T=1600 は仮値。rank=det/trace は lambda_min/2 以上 lambda_min 以下（trace=0なら0）。各cell最上位を最大1点選び、空cellは空のまま。比較: 従来固定16点（品質選別なし）、同じ144候補の全体top16（NMSなし）。品質は局所的で、周期模様や動体・幾何学整合を保証しない。
現consumerは全16スロットのcapture成功を要求し、空cellをそのまま渡せない。次回は有効スロットmaskと最小点数/分布判定を明示し、参照保存と観測有効性を分離する必要がある。無効点を固定点で埋めない。

## ホスト思考実験
tests/grid_feature_selection_model.js をJS実行環境で実行。Node再現コマンド: node tests/grid_feature_selection_model.js 。seed 123456789、合成画像6種、正解並進(+1,-1)px、予測は旧位置、r2のみ、既存SADの勾配/残差/差分/境界と局所逆検査を模擬（C++そのもの、r4再探索、IMU回転、ノイズ、実画像ではない）。1932 checks PASS。correct/selected:
| 合成画像 | 固定 | grid | global | 選択セル数 grid/global |
|---|---:|---:|---:|---:|
| flat | 0/16 | 0/0 | 0/0 | 0/0 |
| diagonal_ramp | 0/16 | 0/0 | 0/0 | 0/0 |
| full_random | 16/16 | 16/16 | 16/16 | 16/11 |
| sparse_islands | 3/16 | 16/16 | 16/16 | 16/16 |
| clustered_islands | 2/16 | 2/2 | 16/16 | 2/2 |
| periodic_2px | 0/16 | 0/0 | 0/0 | 0/0 |
全条件で誤採用=0（この合成入力に限定）。clusteredではglobalの点数が多くても2セルのみ、gridは2点に留まるため観測としては棄却候補。periodic_2pxは今回の固定サンプリング位相では全勾配が同方向になり品質ゲートで全点棄却された（固定点方式ではSADで棄却）。これは疎サンプリングの位相依存性を示す。別の理論反例として x周期2・y周期4 の繰返しタイル（各行 [0,100], [180,230], [30,210], [220,60]）では偶数top-leftでA=224800, B=244000, C=315200、最小固有値21848.76（別途JS計算）となり品質ゲートを通る。それでもx方向2pxずれた同一パッチが存在し、今回の+1px移動/r2探索では同一SAD最小値が生じるため差分ゲートが必要（理論、追加追跡試験は未実施）。globalにはNMSがなく、一般的なGFTT全体の比較ではない。人工的に候補位置に置いた島はgridに有利であり、実画像上の優位を証明しない。

## 資源予算（理論）
144候補×16=2304勾配組/枚、各3乗算累積=6912、最大6912画素読出し（キャッシュ/PSRAM別）。各候補のa,c<=1,040,400、|b|同様、積は約1.083e12以下で64bit必要。固定点座標を16個×(int16 x,y)＋uint16 maskとすると論理66B。scoreを全画像保存する必要なし、cell内bestだけを逐次保持可能（実装サイズ・stack別）。rankの除算/64bit積のESP実行費用は未知。仮に1勾配組30cycles、1候補200cyclesなら97920cycles=0.408ms/枚（240MHz）、10Hzで片core0.408%、全体0.204%。これは仮定であり実機測定や上限保証ではない。従来SAD最大71936画素比較/枚の試算に追加。全点を毎フレーム再選択する案はトラック寿命を短くする可能性があり、将来は失敗セルのみ補充して比較する。

## 次回
C++固定容量selectorと回帰、valid-mask対応（ゼロ点・部分capture・リセット）、選択時間/セル分布の診断を比較envへ。仮校正のまま姿勢補正を有効化しない。次いでロバスト相対回転推定と並進退化判定、実機CPU余力probe。既存ファーム・基本方針・CIは変更しない。実機未接続、精度・CPU・RAM未検証。
