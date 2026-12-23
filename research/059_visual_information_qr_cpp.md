# 059: 固定容量C++視覚情報QRと軸別数値回帰
2026-12-23 JST。開始main 2b2ac01c7283016d68c459ded0a5854ae43fd714。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、058とそのJSモデル、既存rotation_map_observation.hpp、CIを確認。実機未接続。

## 問いと原典
058の白色化済み行から、IMU事前を混ぜずに最大3行の回転情報を固定容量C++11で取り出せるか。総合ノルムだけでなく各回転軸の情報を検査する。
- OpenVINS nullspace projection https://docs.openvins.com/update-null.html
- OpenVINS measurement compression https://docs.openvins.com/update-compress.html
- M5Stack公式 https://docs.m5stack.com/ja/core/AtomS3R-CAM (240MHz dual core)
上流の固定commitは未取得、外部コードの移植なし。既存MAP行は回転3列が先、今回の白色化入力は並進3列が先である点に注意。

## 実装
include/visual_information_qr.hpp: 呼出側所有の32x7 float scratchをその場で変換。白色化された [N J b] のNをGivensで消去し、残りのJを列ピボット付きQRで圧縮。回転軸の元の順序を復元する。出力は単位雑音の線形行であり、角度推定値や独立なMAP事後分布ではない。ランク1/2でも逆行列を作らず渡せる。最大32行、入力絶対値1e6以下、NaN/Inf拒否、並進rank不足は全棄却、回転rank0は無観測。閾値1e-5は058の暫定値。既存の10点/空間分布/時刻/epoch/残差/ロバスト選択のゲートはこの汎用数値部品では実装しない。既存ファームウェアは変更せず、姿勢出力にも接続しない。

## ホスト実行
tests/visual_information_qr_host.cpp: seed59001、10〜16特徴点、fx145/fy152、分布幅1と0.1を各600件。独立double再直交化MGSでNの直交補空間へ投影し、各軸 j の情報対角 I_jj=||J_j||^2 とrhs h_j=J_j^T bを比較。同じFP32入力を基準とする。
- 1200件全てrank3、4805 checks PASS（各条件でrank/最大回転数と軸別3件、別途rank1/0・並進退化・NaN・行数上限の5件）。
- 最大軸別情報相対差 0.000246258 (0.0246258%)。
- 最大rhs差 / (||J_j|| ||b||) = 0.000162398 (0.0162398%)。rhsがゼロ付近でも割らない正規化であり、姿勢角誤差ではない。
- C++11 g++ -O2 -Wall -Wextra -Werror -ffp-contract=off と ASan/UBSan -O1 -g -ffp-contract=off の両方で同じ数値を確認。初回のテストの軸添字誤りはコンパイラが検出し、修正後に実行成功。
- PC sizeof scratch/result=896/60 B。Git blobが実際のホスト試験ファイルと一致: header b26ef8ca0e92f6d52a1f85af191e532f050090ee、test 1d5823a3bb9c7690b3fff09301501418a680b165。
- off-diagonalは厳密rank1の交差項を確認しただけであり、全方向固有値の誤差や弱観測のFP32閾値適合性は未検証。
CIに同一最適化ホスト回帰を追加（290c462760da6a1d6c493f55c6bcee6def8d1806）。新CI結果未確認。対象ヘッダはまだファームから参照されないため、既存ESP32ビルドが成功しても今回の部品の対象コンパイル成功とはみなさない。

## 資源
固定行列896 B、結果60 B（ホストABI実測）、追加画像バッファ0 B、最大171 Givens、主要行更新2464乗算/1232加減算（058の理論上界）。その他のノルム・hypot・除算等は別。仮に10万cycle/観測なら片コア0.417ms、10Hzで2コア合計0.208%、30Hzで0.625%。hypotの対象ライブラリコストは未計測、保証上限ではない。scratchの配置と関数の追加stack、ターゲットABI、CPU実測は未確定。動的確保は部品内に明示的にはない。

## 次回
既存RotationMapInputから回転/並進列を入れ替えて白色化し、時刻・epoch付きの独立視覚候補を生成する診断アダプタとESP32対象ビルドを追加する。弱い固有方向の情報量・残差tail/選択ゲート、clone観測ヤコビアンと相関管理を検証する。実画像、実機姿勢精度、CPU/RAM、座標・同期・モデル誤差は未検証。既存方針は変更しない。
