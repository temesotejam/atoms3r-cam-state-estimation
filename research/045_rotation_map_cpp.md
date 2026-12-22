# 045: 固定容量C++の6変数MAP診断基準と時刻付き事後共分散
2026-12-22 JST。開始main 484d8161aa4f51d3541ef60ca1865fccf5ace956。README、AGENTS、PROJECT_POLICY、TINY_NN、research索引、040/041/044、既存consumer・rotation_prediction・CIを確認。基本方針、既存ファームウェアを変更しない。

## 問い・資料
040の全点MAPを、画像を保持せず、固定容量・単精度・共分散付きで実装できるか。041のロバスト版は次の比較対象として残す。
- MIT Vision Book: https://visionbook.mit.edu/2d_motion_from_3d.html （040の幾何学モデル）。
- Netlib LAPACK SPOTRF: https://netlib.org/lapack/explore-html/d2/d09/group__potrf_gafc806a229db445c723f8e1abc2ef4370.html 、SPOTRS: https://netlib.org/lapack/explore-html/d3/dc8/group__potrs_gaa14667c816c78f9d1dcae9017e473746.html （正定値対称行列のCholesky分解と複数右辺。参照資料のみ、外部コードやライブラリは組み込まない）。
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、公称値）。

## 設計
入力は予測された未丸めのピンホール画素と観測パッチ中心、fx/fy/cx/cy、参照/現在時刻us、epoch、最大16点。既存RotationPrediction::project(x+3.5,y+3.5)と測定top-left+3.5を使用する接続を想定。現consumerは予測画素を公開しないので次回値コピーを追加するか履歴再取得が必要。画像解放後かつhistoryロック外で計算する。カメラray左回転残差delta[rad]、共通奥行き並進eta=t/Z（無次元、実距離でない）。040の画素sigma=1/sqrt(12)、事前0.12deg（両方未校正）、041の分布条件10点以上、幅60/40px以上、3象限以上。140msペア上限。Qのchi-square(2n-3) 99%点は仮定成立時のみ確率的解釈可能。単一フレームの静止場面保証なし。全点版なので誤対応に弱い。
6x6正規方程式の下三角を累積し、同じ領域でCholesky分解、1 RHS solveと3追加RHS solveで回転事後共分散の全3x3ブロックを得る。近い特異性のpivot guard=元対角の1e-6倍を暫定採用。条件数の保証ではなく、正規方程式は条件数を二乗する。共分散は事前を含むので独立視覚観測として再融合してはいけない。今後は事前を除いた視覚情報と過去状態との相関を扱う。候補のみfresh判定（現在epoch、未来時刻拒否、age上限は呼出側指定）。同時実行の原子性、再利用防止、実際の公開期限・校正は呼出側の責任。棄却時はdelta/covゼロだが無効であり、ゼロ分散の測定ではない。

## ホスト実行
include/rotation_map_observation.hpp blob 24235a43e7a7127b9d8fabf4c7a6e1fa03de2a33、tests/rotation_map_observation_host.cpp blob aefff443ac4f22fa3be3bc6b8668400169818c40。
実g++ C++11 -O2 -Wall -Wextra -Werror、ASan/UBSan -O1の両方で28,008 checks PASS。seed45001、2000件、10〜16点、fx145/fy152、広い格子+jitter、ほぼ一定並進画素残差+小一様ノイズ。独立double pivoted Gauss-Jordanの同じ線形モデルとの比較で最大delta差5.66812701e-08 rad、最大共分散要素差4.95119991e-11 rad^2。これは数値実装の一致であり姿勢真値精度ではない。ゼロ残差、大外れ値棄却、NaN、17点、0間隔、140ms超、9点、狭い分布、fresh期限/epoch境界も確認。全退化形状、共分散固有値、ロバスト版、非線形投影との一貫性、実画像は未検証。
再生: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/rotation_map_observation_host.cpp -o /tmp/rotation_map && /tmp/rotation_map
ホストsizeof: 入力304B、出力88B。-fstack-usageでestimateRotationMap 464B、solve 8B（個別関数の値、合計スタック上限ではない）。ターゲットABI、タスクstack high-water未測定。新CIは追加したが結果未確認。

## 資源
固定容量、動的確保なし、追加画像0B。最大16点で864主要MACの正規方程式累積、192残差MAC、分解35積和、4 RHS×30三角代入積和=120、合計1211主要積和相当（他に係数生成、スケール、二乗和、平方根6回、除算、判定等）。行を逐次生成し32行を保存しない。仮に3万cycle/観測なら片コア0.125ms、10Hzで2コア合計0.0625%、30Hzで0.1875%。実測でも保証上限でもない。既存SAD+特徴選択の最大仮定1.703%と合わせ10Hz約1.766%（部分処理のみ、OS/カメラ/IMU等除外）。ロバスト化は別途計測。

## 次回
独立consumerの比較envで未丸め予測座標をコピーし、画像/履歴ロック解放後に本基準を接続、時刻/epoch/鮮度を再確認して診断のみ公開する。次に041の有界ロバストC++版と比較、条件数と共分散の検証、全SAD計数、他タスクCPU余力probe。今回の実機、ESP32実行時間、実機RAM、融合精度は未確認。
