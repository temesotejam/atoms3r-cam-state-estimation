# 069: 固定容量C++ 物理視覚ヤコビアン
2026-12-23 JST。開始main b595960064e093f567aea575751e072c6549b261。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、061/068、rotation_prediction.hpp、timed_visual_candidate.hpp、visual_information_qr.hpp、clone_joseph_update.hpp、clone_lifecycle.hppを確認。068 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51318668477 の22 job全successを取得。実機未接続。

## 問いと原典
061の物理的な6列観測ヤコビアンを、既存QRと12状態Joseph部品の間で、非単位外部回転も含め固定容量FP32にできるか。OpenVINSのカメラ測定ヤコビアン https://docs.openvins.com/update-feat.html 、観測圧縮 https://docs.openvins.com/update-compress.html 、可観測性/FEJ https://docs.openvins.com/fej.html を確認。既存061の右誤差規約による独立導出、上流SHA未固定・コード移植なし。ハードウェア公称値 https://docs.m5stack.com/en/core/AtomS3R-CAM 。

## 実装・契約
R0,R1: IMU→world、C: IMU→camera、D=C R1^T R0 C^T: 参照camera→観測camera。右誤差R_i,true=R_i Exp(e_i)なら D_true=Exp(-C e1) D Exp(C e0)。QR白色化行 [B_x,B_y,B_z,rhs] の観測行は H=[B D C,-B C] (参照clone、観測cloneの順)、z=rhs。12状態の先頭6列は既存Joseph部品で暗黙ゼロ、biasは交差共分散で更新しうる。rank 1..3、未使用行ゼロ。D/Cは追跡線形化点の不変snapshotであること、epoch/時刻/revision/校正revisionの照合をcallerが保証すること。今回の部品はsnapshotの実生成や照合を行わない。古いDで得たrhsを新しいDに無条件で適用しない。再線形化/再基準化は未実装。
行直交性・行列式+1・有限性を検査（許容1e-3は暫定、厳密SO(3)投影ではない）、反射を拒否、active row有限性と絶対値1e7以下を検査、失敗時out不変。tail/NIS判定、観測校正、名目姿勢注入、task同期、時間補償は変更しない。QRを事前なしで抽出しても探索や線形化はIMU依存であり、観測独立性を保証しない。

## ホスト検証
tests/clone_visual_jacobian_host.cpp seed69001。g++ 14.2.0 -std=c++11 -O2 -Wall -Wextra -Werror、および別のASan/UBSanビルドで実行PASS。ランダムな非単位R0/R1/C 1200組、rankを1/2/3各400条件、double行列の中心差分±1e-6rad（右誤差を独立に回転行列へ注入、skewから微分を取得）、共通world回転gaugeの3軸、無効rank/反射/非有限行の棄却後出力不変。結果 cases=1200 checks=66000 max_error=6.40832313e-07 max_gauge=6.56378049e-07 snapshot=72 rows=88。Hの最大絶対差とgauge残差は合成行の係数誤差であり、実姿勢精度ではない。単一観測のgauge検証であり、時系列FEJ整合性は保証しない。ローカルgit接続DNS失敗のため独立ヘッダと試験のみコンパイル、実際に試験したblob SHA header 286f4d6249056a425df98d352e53a33009555465 / test 5e833ce167cb3b4b327b8a6a3fce36ce1b998458 とGitHub取得SHA一致。CIに試験追加、確認時点で新run取得なし。既存Josephへのend-to-end接続は未検証。

## 資源試算
PC sizeof: snapshot72B、H/z/rank結果88B。主要局所配列DC36Bとstaged result88B、ABI/stack未測定。追加画像0B、動的確保0回。D*Cは27 MAC、B*(DC)とB*Cは合計18r MAC、最大81 MAC（SO(3)検査の54積算・行列式、分岐、コピーは別）。仮に検査込み2000cycle/観測なら240MHz片コア8.33us、2コア合計10Hz 0.00417%、30Hz 0.0125%。実測ではなく仮定、QR/Joseph/IMU伝播/同期負荷は含まない。

## 次回
新CI確認。D/Cのimmutable snapshotを参照bank/clone ticketと一体にする契約、あるいは高周期6状態＋clone交差共分散のブロック伝播（密積との比較）。その後nominal injectionとtransaction、実機校正・同期・負荷評価。基本方針・既存ファームウェア不変。
