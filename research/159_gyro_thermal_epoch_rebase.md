# 159: 温度校正変更時の残差bias rebaseと履歴epoch境界

2026-12-27 JST。開始main adba9f373de60e5c47e5eb9c03ff7d305fba0cd0。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、158、実thermal history/live output、clone_live_output/atomic propagation/history atomic/lifecycle/owner transaction/IMU ingressを確認。基本方針、本番、baseline、CI変更なし。

## 問い
温度補正モデルを更新しても、補正済み角速度の不連続を避けつつ過去の遅延観測を安全に扱えるか。omega = raw - bT(T) - br。境界で有効な温度 T* における delta = bT_new(T*) - bT_old(T*) として br_new = br_old - delta。総biasは境界で保存される。決定論的な加算座標変換ならbias誤差のJacobianはI、P変更不要。ただし推定された温度係数の不確かさを無視してよいという意味ではない。温度変化後は差分delta(T)-delta(T*)が新たに残り得る。

## 既存コード監査と推奨契約
- thermal historyは同じobserved時刻で異なる補正値を拒否。live outputは一つの残差biasを全replay区間に適用する。従って新残差と旧温度履歴の混在は不可。
- clone owner transaction resetは視覚cloneをdiscardし6次元inertial marginalを保持、clock resetは時刻を維持する。transportは旧worker drainを独立管理。IMU ingressは旧epochを棄却する。これらを利用した校正変更はまだ未接続。
- 推奨: 新規視覚dispatch停止、旧ticketを無効化しACK drain、旧補正で境界t*まで伝播し成功を確認。新旧モデル/有効温度/残差のfiniteと新epochを事前検査。境界のq・累積品質・Pを保持し残差をrebase、履歴・参照bankをepoch切替し、境界の同一生gyro標本を新モデルでseedする（時刻と観測鮮度は捏造しない）。新epochの2点が揃うまで出力wait。新epochの旧時刻画像を混入させない。owner/producer同期と失敗時の不可分性は別途実装・検証。旧データが残るまま残差だけ変更しない。
- 温度が未取得/期限切れなら通常の校正変更は保留する設計案。校正変更は姿勢を再観測しないので累積品質をfreshへ昇格しない。視覚欠測からの復旧・温度欠測時の更新・強制変更方針は別途検証。
- 全履歴を跨ぐ別案は区間毎にモデル世代と対応残差を管理する方式。今回のsplitはoracle参照であって、旧epochの履歴を維持する実装を推奨するものではない。

## 合成試験
tests/gyro_thermal_epoch_rebase_model.js をV8で実行した関数そのまま保存。独立double quaternion指数積分、15区間（16標本相当）、200/400/1000Hz（計算上の周期）、16決定論的運動seed、切替位置14、delta norm 0.05/0.2/0.5/2 deg/s。2688条件・13449 assertions PASS（うち9件は温度傾き試験）。既存C++ kernel/実データなし。2deg/sはストレス値で公称温度係数からの通常値としない。
| Hz | delta deg/s | 新残差を全履歴に適用 RMSE deg | rebase無し RMSE deg | 正しい分割最大 deg |
|---|---|---|---|---|
|200|0.2|0.008514|0.008514|1.78e-15|
|200|0.5|0.021284|0.021284|1.78e-15|
|200|2|0.085137|0.085135|1.78e-15|
|400|0.5|0.010643|0.010643|8.21e-16|
|1000|0.5|0.004257|0.004257|4.10e-16|

全条件で境界からの正しいreplayとoracleが1e-10deg以内。誤った旧履歴再生の上限は |delta|×旧履歴長、rebaseなしは |delta|×新履歴長（SO(3)距離の三角不等式）。200Hz/2deg/sの最大0.14deg。短時間履歴誤差は小さくても、残差rebase無しでは誤差が継続する。温度傾きの差が0.01deg/s/K、60秒で+20Kの単軸直線ランプなら境界連続でも終端6deg（補正残差の更新なし、真のbiasを固定した反例）。0.005/0.01/0.02 × 5/20/40Kの9条件で解析式と1e-8deg以内。

## 資源
校正更新時のみ3軸の差分・再代入（6 subtract、モデル評価別）、既存epochを再利用なら追加履歴/画像0B。新旧補正と残差候補の局所値36B（float32×9）、状態backup/stack/compiler別。1000 cycles/変更、仮に1Hzなら240MHz×2全体0.000208%（理論、変更自体は稀な管理操作を想定）。ACK待ち・gyro再seed・視覚参照再確立の停止時間は未測定、CPU試算に含めない。境界から次の標本まで理想200Hzで5ms、400Hzで2.5ms、1000Hzで1ms。旧視覚ticket drainの壁時間は別。通常運転は追加演算なしを目標。

## 一次資料・参照
- https://docs.m5stack.com/en/core/AtomS3R-CAM （公称240MHz×2、2026-12-27確認）
- https://www.bosch-sensortec.com/en/products/motion-sensors/imus/bmi270 （公開TCO±0.02 dps/K、2026-12-27確認）
- https://docs.openvins.com/propagation.html （IMU bias measurement/error state、2026-12-27確認。rebase契約自体は本研究の導出）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/adba9f373de60e5c47e5eb9c03ff7d305fba0cd0/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/adba9f373de60e5c47e5eb9c03ff7d305fba0cd0/include/clone_owner_transaction.hpp

## 次
実nominal kernelとbaselineの同一C++比較を継続（本回はDNS失敗でローカルgit取得不可、GitHub連携で原文確認しV8試験）。C++のowner校正rebase preflight、epoch切替と失敗/旧ticket drain、同時欠測、CI/ESP32 build。実機・実画像・実温度・実CPUなし。
