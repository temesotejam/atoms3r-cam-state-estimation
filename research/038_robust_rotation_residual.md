# 038: 有界2点コンセンサスによる小角度回転残差と並進の反例
2026-12-22 JST。開始main a1167768a306579744107e4090f8859ec94ad8aa。README、AGENTS、PROJECT_POLICY、TINY_NN、research索引、037、022、shared_patch_consumer.hpp、rotation_prediction.hppを確認。037のCI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50970514298 のジョブ一覧は12/12 completed/success（host、firmware、grid-patchを含む10 camera env）。実機未確認。

## 問いと出典
16対応点以内で、IMU予測からの小さな3軸回転残差を、外れ値に強く固定上限付きで推定できるか。また、並進を回転として誤採用する条件は何か。
- Longuet-Higgins & Prazdny, The interpretation of a moving retinal image, 1980-07-17, DOI 10.1098/rspb.1980.0057, https://pubmed.ncbi.nlm.nih.gov/6106198/ （原著の書誌・抄録確認。以下の式は独立にピンホール射影から導出）。
- Fischler & Bolles, Random sample consensus, 1981-06, DOI 10.1145/358669.358692, https://dl.acm.org/doi/10.1145/358669.358692 （コンセンサスの原著。今回は乱択ではなく全候補ペアの決定論的列挙）。
- M5Stack公式 https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core、GC0308最大30fps、8MB PSRAM）。
- 既存の回転方向・8x8パッチ中心の契約: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a1167768a306579744107e4090f8859ec94ad8aa/include/rotation_prediction.hpp 。consumerは画像解放後に値コピーされた対応点を公開する診断部品で、姿勢補正を行わない。

## 幾何と制約
右x、下y、前z。IMU予測で回転した静止点rayを [x,y,1]（正規化画像座標）、真のray回転を exp([delta]x) R_pred とする左残差 delta [rad]。一次近似は dx = -xy*delta_x+(1+x*x)*delta_y-y*delta_z、dy = -(1+y*y)*delta_x+xy*delta_y+x*delta_z。各行にfx/fyを掛けて画素残差で解く。並進tを座標変換後のrayに加えると一次項は [(t_x-x*t_z)/Z,(t_y-y*t_z)/Z]、奥行き依存。機体姿勢の補正符号とは異なる。既存R_pred=R_CI R_WI(t1)^T R_WI(t0) R_CI^T に左から掛ける相対ray回転であり、絶対Yawを与えない。

今回はf=145px、cx=79.5、cy=59.5、160x120、4x4中心格子、R_pred=Iに限定。厳密なRodrigues投影で観測生成、整数左上に対応する中心の0.5px格子に丸める。正規化残差の基準座標には実装時、整数丸め前の浮動小数点IMU予測投影を使うこと。実際のconsumerは予測座標を観測に含めないので、時刻/epochと同じ予測を再構成するか同じ値を保持する必要がある。calibration、歪み、rolling shutter、追跡由来の相関は未モデル化。

全点最小二乗と、2点から3変数を解いてコンセンサスを採る方式を比較。距離40px以上のペアのみ、残差norm<=0.04rad、点のユークリッド残差<=1.1px、最大inlier数と最小inlier SSEで候補選択、inlierで1回再fitして再score。最終集合は8点以上かつ全点の60%以上、x/y幅60/40px以上、3象限以上を要求。閾値は暫定、絶対pivot閾値は実機数値安定性を保証しない。分布条件が成立しない最大コンセンサスは棄却（次点探索なし）。同じ画像の別対応がない限り反復しない。

## ホスト実行
tests/robust_rotation_residual_model.js (blob 17c10f520e8efb43f989f4f2859fcb5ab3e6a707, code commit 34af4ef3dbd3175ff0ebb9ceab54ffd1df561ba0)。JS実行環境で8条件・8 assertions PASS。Nodeで再生: node tests/robust_rotation_residual_model.js（Nodeプロセスでの再実行は未実施）。最初の版は参照中心を整数、観測のみ半整数に丸める不整合があったため訂正し、丸めありゼロ回転も試験した。下表は訂正後のみ。真値純回転delta=(0.006,-0.008,0.004)rad（約0.617deg）。誤差は小角度ベクトル差の2ノルム[deg]で、厳密なSO(3)測地距離ではない。実画像/SADの成功率ではない。

|条件|全点LS誤差deg|consensus誤差deg|最終inlier/16|判定|
|---|---:|---:|---:|---|
|純回転・丸めなし|0.0012|0.0012|16|採用|
|純回転・丸めあり|0.1961|0.1961|16|採用|
|4点に(+4,-3)px誤対応|0.5360|0.2497|12|採用|
|狭い12x12px範囲に集中|0.2433|--|0|棄却|
|純並進10mm・Z=1m|0.3576|0.3576|16|誤採用|
|純並進10mm・Z=0.5,1,1.5,2m|0.5488|0.5218|12|誤採用|
|12点の同方向+2px移動（真の回転0）|0.6767|0.6949|12|誤採用|
|静止・丸めあり|0|0|16|採用|

少数の粗大誤差と集中点には有効だが、全16点が分散して一致しても、実際は並進である反例が存在。特にf=145pxで1m先10mm並進は1.45pxの投影移動、0.5m先では2.9pxであり、IMU予測残差に容易に混入。純回転fitのinlier率・SSEだけでは回転と並進の識別を保証できない。多数の同方向移動物体も同様。姿勢補正へ直接接続しない。次回は画面上の共通シフト/放射状フローを加えたnuisanceモデルとの比較、情報行列の退化検出、IMUの運動/バイアス事前分布を利用した棄却の効果と代償を調べる。単眼だけでは一般の奥行き・距離・回転との分離に条件が必要。

## 有界計算・RAM試算（仮定）
N<=16、候補pair<=120、score点評価<=120*16+16=1936、solve<=121。今回の最大実行は108 pair fit、1744点score。時間はホスト上でも未計測。固定容量C++案: J 2x3とb 2成分の16点float配列512B、分布座標2成分128B、3x4拡大行列48B、inlierマスク2B×2、回転ベクトル12B×2、合計716Bの論理作業領域（局所変数、アラインメント、予測生成、呼び出しスタック等除外）。既存観測レコードとは別の作業領域で、追加画像バッファ0B。JSオブジェクトの実RAMではない。

240MHz×2、1行の正規方程式累積80cycle、3x3 solve 600cycle、1点score 100cycle、1点準備200cycleと仮定すると、最大 (120*4+32)*80+121*600+1936*100+16*200 =310360cycle/枚、片コア1.293ms/枚、10Hzで全体0.647%、片コア1.293%。30Hzなら全体1.940%。距離判定、分布、候補選択、ロック、投影、その他処理は除外した部分予算で、保証された上限時間ではない。037の特徴選択＋SAD 1.703%に加えると10Hz全体約2.35%（同じ仮定の部分合計、OS/カメラ/IMU等を含まない）。分割/早期終了による削減は実データで比較。まず誤補正の回避を優先。

## 次の作業
純回転仮定が破れた場合の低負荷判別/退化評価、非単位IMU予測と誤差の符号テスト、C++固定容量実装と診断接続、全SAD計数と他アプリ余力probe。今回はホスト幾何モデルと調査記録のみ。ファームウェア、CI設定、基本方針、目標値を変更しない。実機、実画像、実測CPU/RAM、融合精度は未確認。
