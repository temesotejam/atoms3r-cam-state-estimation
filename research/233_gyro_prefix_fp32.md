# 233: FP32 prefix 長時間差分・ring wrap・有界再基準化
2026-12-31 JST / 開始main e51d1d061c6932d40c9298f34a74b0768b3f0794

## 問い
#232の回転prefix Pと右bias Jacobian JをFP32で長時間保持すると、短区間の J_b - D_ab^T J_a はどの程度誤差を生むか。16標本ringを維持したまま固定長blockで再基準化し、境界を跨ぐqueryだけ局所再積分する案を比較。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#232、実clone_gyro_history.hpp（blob d9e5af2c913e5ae7c543e2b4d95fe4794ed9b9e6）確認。既存研究・本番変更なし。#232 push CI検索0件、成否不明。

## 合成モデルと結果
tests/gyro_prefix_fp32_model.js（blob 8f9c5e6f185ec5e5d9828c2901cbc63cb8aeb60c）。V8上で同じ計算・assertの本体を実行し、コードを保存。保存ファイルそのもののNode起動はGitHubへの直接DNS接続失敗のため未実施。Math.froundはq/Jの格納・query出力ごと（各区間D/Jも丸める）、その他演算はdouble。純FP32の全演算丸めやXtensa FMA/三角関数の挙動とは異なる。参照は区間の直接double積分。外部コードなし、#232の自作SO(3) helperを再利用。

### 静止の厳密な1軸反例
w=0、J=-t I の成分をfroundで毎tick加算し、16標本ringの最古・最新差を取る。db=0.5rad/sとした数値誤差（真の短区間bias補正との差）。合計432万tick。
| Hz | 運転時間 | 15区間の真値[s] | FP32差分[s] | 角度差[deg] |
|---:|---:|---:|---:|---:|
|200|60s|-0.075|-0.07501602|0.000459|
|200|600s|-0.075|-0.07507324|0.002098|
|200|3600s|-0.075|-0.07324219|0.050358|
|1000|60s|-0.015|-0.01499176|0.000236|
|1000|600s|-0.015|-0.01464844|0.010072|
|1000|3600s|-0.015|-0.01464844|0.010072|

累積加算の丸めと近接値の差の両方の影響。3600s時のprefix絶対値3565/3530sに対しFP32間隔は約0.000244sで、1kHzの1msに対し無視できない。1時間の誤差を姿勢ドリフトそのものと混同しない。dbは合成ストレス仮定。

### 3D回転、60秒
200/1000Hz、w=[3sin(1.7t)+0.5,5cos(0.83t),12+4sin(0.37t)]rad/s、db=[0.3,-0.4,0]rad/s、16標本ring、7tickごとにquery、長さ1～15標本間隔をLCG seed 233+Hzで選択。標本境界のみ。B=0無期限、B=64/256で絶対標本IDがBの倍数のとき新しいprefixをidentity/J=0にする。境界を跨ぐ場合はリング内の個別D/Jから局所合成（追加指数0のモデルだが、実機でD/Jを保存しなければ再計算必要）。全10281 query×3方式=30843比較、slot ID/上書き確認、有限値・件数・リセット方式の合成許容値0.01deg assert PASS。
|Hz|B|cache hit/全query|境界fallback|J誤差最大(Frobenius,s)|補正数値誤差最大[deg]|RMSE[deg]|
|---:|---:|---:|---:|---:|---:|---:|
|200|0|1712/1712|0|1.956e-5|0.00003239|0.00000589|
|200|64|1482/1712|230|1.408e-7|0.00002026|0.00000428|
|200|256|1654/1712|58|5.401e-7|0.00001964|0.00000468|
|1000|0|8569/8569|0|4.457e-5|0.00004132|0.00000670|
|1000|64|7510/8569|1059|7.119e-8|0.00001218|0.00000209|
|1000|256|8306/8569|263|3.113e-7|0.00002411|0.00000440|

数値誤差は同じ一次bias補正のdouble局所参照との差であり、線形化誤差は別。変更biasの全区間再積分との最大角度差は200Hzで約0.00759deg、1kHzで最大0.0000978deg。時間幅が75/15msで異なる。60秒試験の値は長時間3Dや実機の保証ではない。実センサ雑音、非等間隔、部分端点、gap、温度revision、実C++/共分散未検証。

## 設計・資源
- B=256では合成fallback率200Hz 3.39%、1kHz 3.07%。一様位相・一様長1..15と仮定すれば平均8/B=3.125%、最長区間では15/B=5.86%。B=64では平均12.5%。実観測は撮影周期との相関により偏るため最悪実行時間は必ず別計測。
- prefix payload 16×(q16B+J36B)=832Bは#232と同じ。境界ID/世代の格納方法で追加分が変わる。8Bのblock IDを各slotに追加する設計なら128B追加、ABI未測定。モデルのD/J ringをそのまま保存するならさらに832B（raw history保持）。実装候補は既存raw履歴から境界時のみ再積分し、この追加配列を省く。画像追加0B。
- cache queryの名目O(1)を維持、境界fallback O(N)で最大15区間。B=256は1.28s(200Hz)/0.256s(1kHz)でreset。全区間長15、10Hz、一様位相、通常query指数上限3、fallback15指数と仮定すると追加指数上限期待値は30+120×15/256=37.03回/s（#232のD再利用前提、J費用は別）。1回1000cycle仮定で0.00772% of 480Mcycle/s。平均負荷が小さくても境界のWCETは最大15指数に戻る。独立IMU側の構築費を入れず採用判断しない。
- 次案: 境界で旧block終端prefixを1個保存（52B payload+ID、reset直前の最終区間Dも合成）。B>=16なら有効ring内queryは高々1境界を跨ぐ。旧側の区間と新側prefixをcomposeすれば全区間再積分を避けられる可能性。終端を保存する前にresetすると境界1区間が欠落するので要検証。raw ring、連続性、epoch、基準bias、温度revision、時刻の検査は省略禁止。
- ESP32-S3は単精度FPU、doubleソフトウェア実装とEspressif公式に記載。安易に全Jをdouble化せず有界prefixを先に比較する。純FP32演算とtarget cycle/WCETを測るまではB=256は比較候補であり仕様ではない。

## 一次資料
- https://arxiv.org/abs/1512.02363 Forster et al. SO(3)事前積分とbias補正（DOI 10.1109/TRO.2016.2597321）。
- https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/performance/speed.html （単精度FPUとdoubleソフトウェア演算、2026-12-31確認、上流SHA未固定）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual-core、C126-CAM/C126-CAM-V1B、BMI270、最大30fps。現行記載は6軸、旧版との差を実機IDで確認すること）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e51d1d061c6932d40c9298f34a74b0768b3f0794/tests/gyro_prefix_bias_model.js

## 次
旧block終端bridgeの境界・ring wrap・部分端点・epoch回帰を比較。D再利用と純FP32 C++/target cycle、共分散、owner確定、backlogと最低視覚頻度、#225/#223/#216/#217/#207統合を継続。CI登録・本番ファームウェア・基本方針変更なし、実機未接続。
