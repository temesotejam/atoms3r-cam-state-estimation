# 144: 姿勢アンカー有効期限・誤再設定の反例（1軸）
2026-12-27 JST。開始main 786674f3fc50dd4757328dc2d9bf0f4c425a2ffc。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、143記録・JSソースを確認。143索引commitのpush workflowは0件。基本方針、本番、CIは変更しない。

## 問い
重力補正経路から分離したアンカーを20秒で失効させる場合、norm gateへ戻す・重力補正を停止する・主姿勢で再設定する・外部宣言で再設定する、のどれが安全か。今回は非識別性の切り出しを優先し、143の3D推定器ではなく1軸の反例モデルを独立に作った。

## 条件と実行
200Hz、60s、8 seed、6条件×5方式、2,880,000 step。実行はV8 JS隔離環境（Node CLI未実行）。14,406 checks PASS（有限性、会計とは別の反例assert）。再現: node tests/clone_anchor_expiry_model.js
ソースcommit d47b4dc72dd307ee60abe33fcd59376fd56c160f、blob 97e0967932f091dc1b6519c0662be2cb793fc891。
真の姿勢角0、残留rate ±(0.15+0.02*seed) deg/s + 有界±0.02deg/s、観測角ノイズ±0.15deg。視覚欠測の模擬は残留rateに同符号0.25deg/sを追加するだけで実際の視覚bias推定は再現しない。主姿勢はrate積分とゲイン1.5/sの重力補正、アンカーはrate積分のみ。norm 0.9..1.1g、方向gate 10deg。20sで失効、periodicMainは20sごとに主姿勢をコピー（補正前）、externalResetは加速度観測角を外部宣言時にアンカーへコピーするが主姿勢の直接リセットはしない。trueRestは42sで並進加速度ゼロを宣言、falseRestは25sで誤宣言。速度・位置未モデル化なので真の静止判定やZUPTではない。閾値・期限は探索値。

## 結果（合成、姿勢RMSE deg）
| 条件 | 永続anchor | 失効後norm | 失効後補正停止 | 定期主姿勢コピー |
|---|---:|---:|---:|---:|
| clean | 1.987 | 0.160 | 4.723 | 0.160 |
| ramp | 5.954 | 7.109 | 10.866 | 6.992 |
| rampOutage | 8.721 | 7.063 | 14.023 | 9.743 |
| camouflage | 7.875 | 8.217 | 4.723 | 5.542 |

rampで失効後normは見かけ傾き5deg超の観測を32291標本採用、補正停止は5883標本。停止しても誤差が積分し続けるため精度は保証しない。定期コピーではrampで24回中10回、rampOutageで15回が5deg超の誤アンカーとなった。falseRestは8/8回が誤アンカー（全RMSE 8.073deg、40..60s RMSE 7.936deg）、trueRestは0/8回（7.314deg、4.393deg）。同じrampで補正停止継続時は40..60s RMSE 14.596deg。外部宣言は正しい場合に有用だが誤宣言時の保証なし。永久方式のexpiredは診断上のage超過であり、運転停止を意味しない。143数値との直接比較不可。

## 非識別性の厳密な反例
符号は重力方向に1gを与える本モデルの定義。角度theta=14degの静止傾斜では加速度観測 (sin theta,0,cos theta)g = (0.241922,0,0.970296)g。水平姿勢でも並進成分 (sin theta,0,cos theta-1)g を加えるとまったく同じ観測になる。どちらもgyro=0、画像相対回転=0（理想的に正しい相対回転のみの出力）。観測normも厳密に1g。視差、既知平面、外部運動制約等を使わない限りこの二つを識別できない。実画像全体が同じとは主張しない。視差や速度観測が利用可能なら別途識別できる可能性がある。

## 実装契約候補と資源
期限を精度保証と同一視しない。一定の残留rate上界B、初期誤差E0とすると単軸決定論上界 E(t)<=E0+B*t。仮にE0=1deg、B=0.33deg/s、20sなら7.6deg。欠測時の上界を0.58deg/sとする例では20sで12.6deg、同じ8deg予算なら約12.1sで失効。実センサの上界は未同定。freshnessや有効性を主姿勢の状態と分けて通知し、時刻・品質・誤差予算を更新する。期限切れを自動的な再同期許可としない。外部宣言の由来と有効期限を保持し、単標本リセットは採用しない。
設計例: uint32 age/timestamp 2個、float誤差予算1個、uint8 mode/valid/source 3個 + alignment = 16B程度（ABI未測定、既存56Bは別）。追加画像バッファ0B、1 stepのage加算と上限比較、仮100 cycles×200Hz=20000 cycles/s、240MHz×2の0.00417%（部分的試算で実測ではない）。
次は3D同一条件でage/uncertaintyと視覚品質を取り込み、明示有効性・復旧経路を評価。並進視差や外れ値、独立した静止根拠の失敗例、軽量方式とclone EKFの同一C++比較。実機ログ/stack余裕確認。本番採用は保留。

## 一次資料
- OpenVINS 開発者文書（慣性による定速条件と速度・視差による静止判定の限界） https://docs.openvins.com/update-zerovelocity.html
- Hesch et al., 2014, VINS可観測性と整合性 https://doi.org/10.1109/TRO.2013.2277549
- M5Stack 公式公称仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM
- 143基準（固定） https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/786674f3fc50dd4757328dc2d9bf0f4c425a2ffc/tests/clone_gravity_anchor_model.js

実機、C++、実画像、視差、画像補正、静止検出器、実機CPU/RAMは未検証。外部コードの転載なし。
