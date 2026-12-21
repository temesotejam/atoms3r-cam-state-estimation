# 021: 疎な整数SADと予測中心探索
2026-12-21 JST。開始時main 61e6bda7eb9190fd2bdc57c2cab32ab3f872bbfa。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、005、020、camera_frame.hpp、CIを確認。方針・目標値変更なし。

## 020 CI
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50768574758 : host、firmware、camera 6環境の8/8 success。queued-logを含む。実機動作未確認。

## 問いと原典
既知の予測中心を受け取る疎な整数パッチ追跡で、画像全体の追加コピーなしに探索を減らせるか。005の演算量計算を実コードへ進める。
- Honegger et al., ICRA 2013, https://hdl.handle.net/20.500.11850/74483 : Cortex-M4上の250Hz optical flow、ジャイロ角速度補償、超音波距離によるスケールを報告。これは別カメラ・別CPUの公開報告でありAtomS3R-CAMでの達成値ではない。
- PX4-Flow 固定commit 6c8cdb3cc04a5854a7b50e76e267e35507a0a0c4 : https://github.com/PX4/PX4-Flow/blob/6c8cdb3cc04a5854a7b50e76e267e35507a0a0c4/src/modules/flow/flow.c （blob f270b5bed9814b24d9dfb509f883109e7276cc90）。compute_diff、compute_sad_8x8、compute_subpixelと探索範囲を確認。ARMのUSADA8による並列SADはESP32-S3にそのまま移植しない。BSD系の原典を参照した独自スカラ実装であり外部コードのコピー・依存追加なし。
- https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz×2、GC0308最大30fps、FOV57.6°、PSRAM 8MB。FOVの方向は明記されず、校正済み焦点距離として使わない。

## 実装
include/sparse_sad.hpp は借用Y8画像（stride/bytes明示、呼出中 immutable、寿命は呼出側の責任）と参照8×8左上座標、次画像で予測した左上座標、半径r=1..4を受け取る。座標はピクセル整数、右下正。完全な探索窓だけ評価し、参照64Bと最大16×16=256Bタイルを一度スタックにコピー。ヒープ確保なし。全候補のSAD、最良・次点、候補数を返す。SAD最大16320なのでuint16に収まる。両軸の隣接絶対差合計（各56組）で弱テクスチャを棄却。暫定閾値: 各軸128、SAD1920（平均30/画素）、次点差64。完全同点は常に棄却、最良が探索端の場合も棄却。r1で有効とするのは中心のみという保守的設計。無効・弱・残差・曖昧・端・okを区別し、ok以外の座標は観測として使わない。誤対応を完全には検出できない。実IMU予測、特徴選択、サブピクセル、YUV、前後整合、回転・並進分離、画像時刻同期は未実装。

## ホスト実行結果
tests/sparse_sad_host.cpp（seed 1234567、160×120、stride164、合成独立乱数テクスチャ、固定1点）。g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/sparse_sad_host.cpp と別ビルド -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer で実行し、両方PASS。実行出力: translations=49 full_candidates=3969 predicted_candidates=1225 pixel_comparisons=254016/78400 match_bytes=16。真値dx,dy各-3..3の49条件で無予測r4、真値から(+1,-1)ずれた人工予測r2とも49/49正解、比較数69.14%減。7,-6の移動は予測ありr2で正解、無予測r4では正解を取得できない。探索端、無効座標、短いbuffer、平坦、チェッカー同点、輝度+40で厳格maxSad=0の残差棄却を確認。輝度試験は既定閾値の性能保証ではない。実IMU、実画像、一般運動の追跡精度ではない。テスト対象blob: header be00a6f0928957b50ab49b755590ee64267f6f6b / test a60b252b80daacd282f516fc0f8fc294773b89bb。ホストCIに追加、新CI未確認。

## 定量比較（理論・仮定）
16点、30Hz、全探索、1比較10CPU cycle仮定、240MHz片コア、2コア全体正規化。005の既存計算を今回のコードの候補カウントと照合。
|r|候補/点|比較/frame|時間ms/frame|2core負荷|元画像論理read B/frame|
|---:|---:|---:|---:|---:|---:|
|4|81|82944|3.456|5.184%|5120|
|2|25|25600|1.067|1.600%|3328|
|1|9|9216|0.384|0.576%|2624|
readは16×(64+(8+2r)^2)、各点の参照再コピーを含む。キャッシュ/DMA転送量ではない。スタック配列320B/呼出、直列処理では16倍にならない。16件出力はPC sizeof 16B×16=256B、他の変数・実機スタック・RTOS・画像2枚の保持は別。参照パッチをフレーム間保持する将来案は16×64=1024B+メタデータ。特徴選択、勾配、コピー、予測、棄却、融合、ログ、OSの時間は比較試算に含めない。r4→r2はSAD比較数3.24倍削減、実行速度の保証ではない。

## 次の課題
実機のIMU予測が±1px以内に入る保証なし。回転予測 p'=K R_current_from_previous K^-1 p、外部校正と時刻差、並進による残差をモデル化し、r2中心からの誤差に応じた有界fallbackを比較する。予測で位置だけを変える今回の8×8 SADは回転によるパッチ変形に弱い。実画像、サブピクセル、露光変動、繰返し・動体、前後整合性が必要。参照画像を共有プールから長時間2枚保持すると1利用者1枚の制約を破るため、参照パッチ保持または別の有界所有権設計を比較する。余力プローブは保留。ファームウェア本体変更なし。実機・CPU・姿勢/位置精度未検証。
