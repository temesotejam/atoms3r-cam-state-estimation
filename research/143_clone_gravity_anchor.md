# 143: 独立gyro/visual-bias姿勢アンカーと明示静止初期化

2026-12-26 JST。開始main 071c672a673afa4aa76ad89875dc0563be70a80c。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、142記録と実JSソースを確認。142 index commitのpush workflow検索は0件。基本方針・本番・CIを変更しない。

## 問い・方式
推定姿勢自身を基準にした方向gateでは緩加速に追従してしまう(142)。重力補正を一切受けない別の姿勢qaを持てば改善するか、またその基準が誤った際の反例は何か。
142と同じ3D回転、seed 1..8、60s、200Hz IMU、10Hz共有frame雑音、10ms視覚遅延、PI 1.5/.08、norm gate 0.9..1.1g、方向閾値10deg。主姿勢qとbias bhは142と同じ。独立qaは別bias baを引いたgyroで積分し、別の相対積分daと画像相対回転との差でbaのみを補正(時定数8s、残差5deg超を棄却)。qaには重力補正も直接視覚姿勢補正も入れない。anchor方式は正規化加速度とqaの予測重力のdotがcos(10deg)以上の時だけ主姿勢のP/Iを有効化。norm/hard基準も診断用qaを計算するが制御に用いない。
stationary30は初期roll誤差30deg、開始1秒の真角速度・並進0、外部から静止と明示された最初の1標本で最小回転による重力初期化を全方式に適用しqaを同期する。静止検出器や運転中の復旧は実装していない。単標本の初期化は雑音・180deg退化に弱く本番採用しない。
rampOutageではrampに加え10..40s撮影時刻の視覚補正を強制棄却。画像参照・相対積分は更新し続けるため、カメラ停止や復帰時の長いpairを模擬したものではない。主/独立biasの両方で同じ強制棄却。

## ホスト実行
node tests/clone_gravity_anchor_model.js
V8 JS doubleで実行、6条件×3方式×8seed×12000=1728000 IMU step、95336 checks PASS。有限・正規化・bias上限・会計・142数値再現・反例・改善の検査であり汎用精度の合格判定ではない。
ソースcommit 42b76c145ab2ca2602b69d9af3631c2bb0ca8aef、blob be3b0737250c079d36db76907659d5744df2c06e。保存後の再取得内容は実行ソースと一致。

| 条件 | norm 全RMSE deg | hard 全RMSE deg | anchor 全RMSE deg | norm / anchor 20..30s RMSE deg | anchor 重力採用 / 96000 |
|---|---:|---:|---:|---:|---:|
| clean | 2.39242 | 2.39242 | 2.41099 | 2.55796 / 2.56732 | 89033 |
| step | 5.99281 | 2.39353 | 2.42133 | 13.69689 / 2.61181 | 74237 |
| ramp | 7.86987 | 7.86987 | 4.67839 | 14.41210 / 7.19619 | 59125 |
| initial30 | 6.02632 | 27.79583 | 27.79583 | 5.95545 / 27.64906 | 0 |
| stationary30 | 3.81540 | 3.81540 | 3.81491 | 4.07145 / 4.07140 | 95858 |
| rampOutage | 7.99090 | 7.99090 | 5.30247 | 14.60802 / 7.72469 | 43791 |

rampの全RMSEは40.55%減、20..30sは50.07%減。急加速では既存hardと同等程度。cleanで独立アンカーのRMSE自体は6.09deg、重力6967/96000標本(7.26%)を誤棄却。rampOutageは2408視覚pairを強制棄却、独立qa RMSE 9.18deg、主姿勢最終RMSE 4.07deg(従来2.06deg)。独立基準も経時ドリフトするため恒久的な真値基準ではない。初期30degのhard/anchorとも全棄却、5s tilt 27.42deg、20s 27.78deg。明示静止初期化ではanchorの5s tilt 0.3734deg、20s 0.1193deg（全姿勢にはyaw基準誤差も含まれる）。stationary30は運動も異なるので初期誤差の直接対照ではなく実装可能性の確認。視覚相対回転のみでは任意の初期絶対姿勢を決められない。

## 資源と理論
FP32追加持続状態 qa 16B + ba 12B + da 16B + pending ra 12B = 56B（alignment, scratch, freshness別）、画像バッファ0B。200Hzで追加2 quaternion積・正規化、1回expを共用可能、重力方向回転とdot、10Hzで残差logとbias更新。仮定: 追加2000cycles/IMU step、2000cycles/vision stepなら420000cycles/s、240MHz×2合計0.0875%、片core0.175%。これは部分的な予算例で実測でも上限でもない。実装はJSでexpを2回呼び、実C++では共用可能。独立アンカーの角度ドリフトは一定残留bias 0.1deg/sなら30sで約3deg（単軸理論、雑音・回転を無視）。参照寿命の設計、freshness、誤棄却率が課題。方向ゲートに用いる閾値は探索値で採用未定。
主姿勢・qaは同じgyro/画像を利用するため統計的独立ではない。「独立」は重力補正経路の分離のみ。一般の並進加速度と重力は瞬間測定で分離できず、相対回転だけで絶対yawや初期tiltを保証しない。実画像の並進視差、時刻ずれ、外れ値、実機CPU/RAM、C++未検証。

## 次の課題
アンカーのage/誤差予算と再アンカー条件を設計し、誤った重力による再設定の反例と視覚欠測後の復旧を評価する。静止宣言の誤り、180deg初期誤差、視覚並進誤差を試験。軽量方式とclone EKFの同一C++比較、実機ログとstack余裕確認。基本方針維持。

## 一次資料
- Mahony et al., 2008, SO(3) observer/bias推定（著者抄録） https://doi.org/10.1109/TAC.2008.923738
- Hesch et al., 2014, VINSの可観測性と推定整合性（著者抄録） https://doi.org/10.1109/TRO.2013.2277549 （本試験はOC-VINSの再現ではない）
- Yang et al., 2022, VINSの可観測方向と退化（著者抄録） https://arxiv.org/abs/2201.09170
- M5Stack公式公称仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM
- 142固定ソース https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/071c672a673afa4aa76ad89875dc0563be70a80c/tests/clone_gravity_innovation_model.js
