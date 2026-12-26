# 145: 回転補償視差の100/300ms比較とアンカー再設定の禁止条件
2026-12-27 JST。開始main 0a6d3110dfc87a92c8a443ee45b7e5b0e4ecabd6。README、AGENTS、PROJECT_POLICY、TINY_NN、research索引、144/143モデル、022/043本文を確認。022/043の回転補償幾何を再利用する考えだが、今回は回転補正推定ではなく144のアンカー再設定に対する並進証拠の非対称利用を検討する。方針、本番、CIは変更しない。

## 問い
相対回転だけでは識別不能な並進外乱に対し、既存追跡点の回転補償残差を100msと300msで比較すると、どの条件でアンカー再設定を止める根拠が得られるか。残差が小さいことは静止の証明としない。

## 合成実行
V8 JSで 6500 試行、18543 assertions PASS。13条件×500 seed、同一seed/点/画像を各方式で共有。再現: node tests/clone_parallax_motion_evidence.js (Node CLI自体は未実行)。160×120相当の中心座標、f=145px仮定、4×4点、奥行き0.8..1.2倍（基準1m/10m）、時刻0/.1/.3sの3D点を正確なピンホール投影（Y軸回転のみ、10deg/sまたは0）。画素雑音SD約0.2px/軸、各フレーム回転予測誤差SD約0.08degと残留rate 0.2deg/s（rotationBiasだけ2.5deg/s）。同一基準フレームの誤差共有。横速度0.02m/s、前方0.1m/s、横加速度2.45m/s²（初速0）、動点4/12個が0.2m/s、全点がカメラと同速0.1m/s、6点消失を比較。カメラ・IMU外部校正理想、レバーアームなし。真値対応IDを仮定し中間追跡成功は未モデル化。実画像・追跡器・加速度ゲート・姿勢フィルタは実行していない。
基準点を推定回転で現時刻へ射影し、対応点の残差二乗の中央値（偶数は中央2値平均）を0.75²px²と比較。12点未満または基準4象限のどれか2点未満はunknown。motionは残差が閾値超（並進の確証ではない）、lowは小残差（静止の確証ではない）。bothは片方motionならmotion、両方lowならlow、それ以外unknown。300msの基準は144までの140ms clone参照制限とは別の座標履歴として想定し、clone寿命は変更しない。

## 結果（各500、合成件数）
| 条件 | 100ms motion | 300ms motion | both motion | both low | both unknown |
|---|---:|---:|---:|---:|---:|
| stationary | 20 | 29 | 47 | 453 | 0 |
| rotationOnly | 20 | 27 | 45 | 455 | 0 |
| slowSideNear | 41 | 284 | 287 | 213 | 0 |
| slowSideFar | 19 | 18 | 35 | 465 | 0 |
| accelSideNear | 498 | 500 | 500 | 0 | 0 |
| accelSideFar | 29 | 494 | 494 | 6 | 0 |
| forwardNear | 70 | 500 | 500 | 0 | 0 |
| forwardFar | 19 | 31 | 47 | 453 | 0 |
| movingQuarter | 53 | 53 | 94 | 406 | 0 |
| movingMajority | 500 | 500 | 500 | 0 | 0 |
| comovingAll | 20 | 29 | 47 | 453 | 0 |
| trackLoss | 0 | 0 | 0 | 0 | 500 |
| rotationBias | 235 | 500 | 500 | 0 | 0 |

0.25g相当の横加速・10mでは100ms 29/500 (5.8%)→300ms 494/500 (98.8%)。一方、静止でboth motion 47/500 (9.4%)、共動全点でboth low 453/500 (90.6%)、遠距離低速で465/500 (93%)。前方遠距離も453/500 low。大きな回転予測誤差で全500 motion。movingMajorityはカメラ静止でも全motion。trackLossは全unknown。短長のORは感度を上げるが静止時誤警報も増える。純回転は静止ではないのでlowをZUPTと同一視しない。加速遠距離の改善は加速開始からの固定時間窓・合成点条件限定。

## 理論と資源
横移動の理想残差 f*d/Z、一定加速度なら d=0.5*a*T²。f145、a2.45、Z10mなら100ms 0.178px、300ms 1.599px。前方移動は中心付近の視差が小さい。長い基準は観測量を増やすが時刻ずれ、回転誤差、追跡消失を増やし、奥行き不明なら速度上限を保証できない。
設計案: 既存追跡IDの基準2座標float×16=128B、別途ID16×uint16=32B（必要時）、timestamp uint64=8B、valid mask uint16=2B、合計170B論理値（alignment/管理・stack別）。最大16 residual float=64B作業領域を再利用。追加画像バッファ0B（既存の連続追跡がIDを維持できる場合のみ）。一般3×3射影を2基準×16点とすると32点射影、各点9乗算6加算+1逆数2乗算、残差2減算2乗算1加算、中央値用挿入sort最大120比較/基準。仮に全追加処理10,000cycles/判定なら240MHz片core 41.7us、10Hzで2core合計0.0208%。既存画像追跡・履歴検索・行列生成・OSは除外、実測ではない。最初の長基準確定は300ms（以後更新方法は未実装）。
アンカー再設定はmotion/unknownなら拒否、lowでも独立した静止/姿勢の根拠が別途必要。期限切れは再設定許可にしない。視覚根拠の鮮度、track ID/epoch、品質、回転誤差予算を確認し、欠測時はunknown、加速中の誤った重力採用の抑制と姿勢有効性を分離。実運用への採用は保留。

## 一次資料・参照
- OpenVINS 開発者文書（慣性による定速条件、画像視差と動的環境の制約） https://docs.openvins.com/update-zerovelocity.html
- Torralba et al., Foundations of Computer Vision, ch.47, 投影と運動場 https://visionbook.mit.edu/2d_motion_from_3d.html
- M5Stack公式 240MHz dual core, GC0308 max30fps https://docs.m5stack.com/en/core/AtomS3R-CAM
- 144固定記録 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/0a6d3110dfc87a92c8a443ee45b7e5b0e4ecabd6/research/144_clone_anchor_expiry.md
外部コード転載なし。次回: 143の3Dアンカーへage/uncertaintyとこの三値証拠を接続し、偽low・誤motion・欠測・初期誤差を同一条件で評価する。追跡ID連続性、140ms参照寿命と分離した座標履歴、実C++比較、実機ログは未検証。
