# 146: 3D姿勢アンカーの誤差予算・三値視差vetoと復旧不能条件

2026-12-27 JST。開始main 6400e156fcf789d4cf0d275cfc4cdb9d7d43e87f。README/AGENTS/PROJECT_POLICY/TINY_NN/研究索引・143/145の本文、143のJS実ソースを確認。方針・本番・CIは変更しない。

## 問い
143の重力補正から分離した3D姿勢アンカーへ144の期限と145の三値視差証拠を接続すると、誤った再設定と正常復旧のtradeoffはどうなるか。lowを静止証明にしない設計を比較する。

## 合成条件と方式
V8 JS double、200Hz、60s、8 seed×8条件×4方式=3,072,000 IMU step、169180 checks PASS。再現: node tests/clone_anchor_budget_veto_model.js (Node CLI自体は未実行)。143の3D quaternion、gyro bias random walk/noise、共有frame相対回転雑音、10Hz視覚bias補正、10ms遅延、重力norm 0.9..1.1g、方向10deg、PI 1.5/.08を継承。24..26sと44..46sは角速度0としたので143と運動は完全一致しない。rampは10..20sに0.25gまで増加、30..40s減少。25sにはramp条件で誤った外部静止候補、45sには全条件で正しい外部静止宣言を供給する（独立した信頼根拠の仮想入力であり自動判定器ではない）。視差kindは測定せず決定的に注入、low/motion/unknown/古いlow(0.4s)/正しい静止時の誤motionを比較。視差鮮度上限0.15sは窓終了時刻からの経過、clone pair寿命ではない。rampOutageは10..40sの視覚相対回転補正も強制棄却。その他は視覚相対回転に並進誤差なし。
- anchor: 143相当、期限なし、再設定なし。
- expiryCandidate: 仮の誤差予算が8degを超えたら重力補正停止、外部候補だけで再設定。
- expiryVeto: 同じ期限、候補+fresh lowのみ再設定（弱い候補を信頼する反例）。
- expiryTrusted: 同じ期限、候補+独立した信頼宣言+fresh lowのみ再設定。
予算は初期1deg（初期30deg不明条件のみ明示無効）、直近0.25s内にanchor視覚bias補正採用があれば0.33deg/s、なければ0.58deg/sで増加、再設定時1degに戻す。実際の誤差上界ではなくヒューリスティック。期限切れでもgyroと視覚bias補正は継続。再設定はqaの重力方向のみ単一加速度標本で整列（180deg退化拒否）、主qやbiasを直接コピーしない。Yaw真値を回復する処理ではない。候補は単発イベントなので再試行/dwellなし。初期30degの誤差と信頼フラグは試験入力。予算によるanchor利用可否と出力姿勢の有効性は別であり、後者の完全な管理は未実装。

## 結果（3次元全60s RMSE deg、小さいほど良い）
| 条件 | anchor | expiryCandidate | expiryVeto | expiryTrusted |
|---|---:|---:|---:|---:|
| clean | 2.650 | 2.651 | 2.651 | 2.651 |
| rampMotion | 4.809 | 6.910 | 5.486 | 5.486 |
| rampFalseLow | 4.809 | 6.910 | 6.910 | 5.486 |
| rampUnknown | 4.809 | 6.910 | 5.486 | 5.486 |
| rampStale | 4.809 | 6.910 | 5.486 | 5.486 |
| rampOutage | 5.559 | 6.843 | 5.841 | 5.841 |
| initial30 | 27.844 | 24.296 | 24.296 | 24.296 |
| recoveryFalseMotion | 4.809 | 6.910 | 6.445 | 6.445 |

rampMotionで候補のみは8/8誤再設定、veto/trustedは0/8、20..30s RMSE 10.854→7.243deg。ただし偽lowではvetoも8/8誤再設定し、全RMSE 6.910deg、最大再設定tilt誤差15.975deg。trustedは0/8（信頼宣言が正しいという試験仮定）。unknownや期限切れlowも拒否。正常復旧時の誤motionは全8回の正しい再設定を妨害、45..60s RMSE 7.354deg、最終tilt RMS 6.669deg（正常なlowなら2.884/0.102deg）。回復の可用性が問題。initial30は期限なしでは最終tilt 27.488deg、45s正しい再設定で0.119degまで復旧。ただし45sまで大誤差のままで、全RMSE 24.296deg。
期限方式が常に高精度ではない。cleanで39.64%のIMU標本が期限切れ、rampMotionで全RMSEは期限なし4.809より悪化。視覚欠測では期限切れ47.58%（通常39.64%）、最終tilt 0.104deg（期限なし3.578deg）、全RMSEは5.841対5.559deg。
重要: cleanの予算内57,944標本のうち12,975標本(22.39%)で実anchor tilt誤差が設定予算を超えた。正しい再設定時でも最大tilt 2.590degで初期予算1degを超える。従ってこの予算を保証誤差、信頼区間、安全な出力フラグと呼ばない。実機では初期化平均・残留bias/雑音同定、相関と欠測を考慮した校正が必要。正しい再設定を妨げる外れ視差に対し単純なlowによるoverrideを禁止したまま、独立根拠の強さと再試行を検討する。

## 資源（論理設計値）
既存143のqa/ba/da等に追加する予算float 4B、視覚補正採用時刻uint64 8B、視差窓終了時刻uint64 8B、状態/証拠フラグ4Bで24B（alignment/候補発行ID/epoch/stack別）。画像を保持する処理は本試験にない。実際に145の追跡座標を保持するならその約170B論理値を別途要する。追加200Hz予算更新を100cycles/stepと仮定すると240MHz片core 0.417us/回、2core全体0.00417%（単発再整列、視差処理、OS、既存姿勢計算を除く）。実測/保証上限ではない。

## 一次資料
- OpenVINS開発者文書: 慣性のみでは定速、視差のみでは動的環境に退化。 https://docs.openvins.com/update-zerovelocity.html
- OpenVINS実装（master可変参照、commit未固定） https://github.com/rpng/open_vins/blob/master/ov_msckf/src/update/UpdaterZeroVelocity.cpp
- M5Stack公式公称240MHz dual core https://docs.m5stack.com/en/core/AtomS3R-CAM
- 143モデルの固定参照 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/6400e156fcf789d4cf0d275cfc4cdb9d7d43e87f/tests/clone_gravity_anchor_model.js
外部コード転載なし。143内部モデルを参考に再実装。ソース commit 2b64c251f9c2c2ae8c4e417473a26fbd4f9f12d5、blob c2640c375f3b44f564956c488c5d372812209e2f、保存内容一致確認。

## 次回
予算の初期誤差・増加率の校正とseed分離によるcoverage評価、静止複数標本平均/180deg復旧、候補再試行・epoch/証拠鮮度の契約、145実投影と3Dアンカーを連続時系列で接続し、並進による相対回転誤差・追跡消失を含める。軽量bias補助の同一C++比較と実機CPU/RAM/stack計測は未実施。基本方針維持。
