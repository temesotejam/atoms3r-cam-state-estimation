# 185: 保持姿勢の予測コピーを利用時点で再認可する条件

2026-12-29 JST。開始main fcfb7344702df23cf0384ba42611805ad026f7b0。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#184、実owner lifetime/retained slot/latch/pose snapshot/予測ソースを確認。今回は実型ビルドではなく、#184の利用時認可・失効競合を優先する。既存header、本番、CI、方針は変更しない。

## 問いとソース監査
predictRetainedThermalPose は slot.read(now) の後に外挿し、TaggedPosePrediction に ticket, q, sampleUs, targetUs, addedBound を保持する。owner envelope は生存期間のみを判定する。正常advanceは旧保持値を許す一方、新しい完了で保持標本が置換され、gap/close/anchor/thermal stale/現行失敗で認可が消える。従って owner一致と現在何か読めることだけでは、古いコピーが現行認可された標本である保証にならない。exact latchの現在ticketと比較する方法は正常advanceで正当な保持標本を拒否する。候補は同一ownerの現行保持slotを利用時刻に再照合し、保持ticket全4フィールド、sample/target順序、期限、予測誤差予算を確認する。予測は信頼されたproducer由来という前提。チェックと外部commitが別なら、その間のgapを防げない。制御側の短いcommit/再認可を同一serialized ownerで線形化する契約が必要。物理出力の遅延は別に計測・予算化する。

## 利用遅延の追加誤差（理論）
標本から予測までh、予測targetから利用までd、端点角速度w、角速度誤差上限 e、角加速度ノルム上限 A。既存addedBound B に、保持した予測姿勢の利用遅延による回転距離上限 (||w||+e)d + A(hd+d²/2) を加算する。三角不等式と角速度ノルムの積分による。3Dでは ||w|| の代わりにL1で保守化できる。これは追加誤差のみで初期姿勢誤差、仮定外の加速、時計誤差を保証しない。Bの既存小角近似と数値余裕を継承し、元のbudgetを緩めない。target以後の再外挿は別案。例: 10rad/s、h=5ms、d=1ms、e=.2rad/s、A=30rad/s²では追加0.010365rad=0.594deg（理論）。

## V8 合成モデル（実C++未実行）
tests/clone_thermal_prediction_use_model.js を実行。単軸一定角加速度、真値の解析積分と正規化Eulerの角度2atan(w*h/2)を比較。e=.2,A=30,reserve=.0001、3速度×4h×5lag×2期限×2温度age×2予算×8イベント。現行slotの状態は抽象モデルで、実RTOSや実センサではない。replace/recoverは利用時刻に存在すると仮定し、明示時刻条件を課した。危険判定は元標本の認可喪失/期限切れ/4極端真値のいずれかで許容誤差を超過。発生率ではない。
```json
{
  "attempts": 3840,
  "issued": 3120,
  "identityAccepted": 2730,
  "identityUnsafe": 2216,
  "readAccepted": 1248,
  "readUnsafe": 734,
  "guardAccepted": 512,
  "guardUnsafe": 0,
  "rejectedState": 2340,
  "rejectedFresh": 132,
  "rejectedBudget": 136,
  "physicalChecks": 12480,
  "maxError": 0.014137249696298818,
  "maxRatio": 0.9929761503309149,
  "retainedAdvanceAccepted": 256,
  "lateRaces": 512
}
```
ownerのみ/owner+任意現行readは反例を残す。ticket+期限+追加予算方式でモデル内の誤受理ゼロ、通常advanceも許容。全guard採用に対しチェック直後gapの反例を別途構成（lateRaces）。このguard自身は同期ではない。最大角度誤差はrad。単軸4端点は3D実機の網羅試験ではない。

## 資源
現行prediction 72B、envelope80B、snapshot96B、slot144Bは#173/#184 PC報告値（今回再測定なし）。利用時に現在slotを再readする実装なら追加snapshotコピー96B/回、1kHzで96kB/s、永続RAM増0B、画像バッファ0。将来の専用metadata照合ならコピー削減可能。L1角速度和と追加誤差評価はO(1)・sqrt/trig不要（有限値/符号検査必要）。例えば再照合＋追加予算500cycle/回と仮定すると1kHzで240MHz片core 0.2083%、2core全体0.1042%、2.083us/回。実測/上限ではなく、lock待ちやactuationは除外。ESP-IDF SMP資料の通り短い排他区間のみを想定し、外挿/任意callbackをspinlock内に置かない。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、カメラ共有の資源制約）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （短いcritical section、2026-12-29確認。固定SDKとの照合は未実施）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fcfb7344702df23cf0384ba42611805ad026f7b0/include/clone_thermal_retained_pose.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fcfb7344702df23cf0384ba42611805ad026f7b0/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fcfb7344702df23cf0384ba42611805ad026f7b0/include/clone_pose_extrapolation.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/fcfb7344702df23cf0384ba42611805ad026f7b0/include/clone_thermal_owner_lifetime.hpp

## 次
実snapshot/prediction型による181/184ビルドと利用時認可API候補の実C++回帰、元slotの同時刻readとcommitの線形化、旧queue退役、161回帰、CI/ESP32ビルド/実機性能測定。ローカルGitはDNS失敗、connector経由で読取。実C++・並行処理・実機は未検証。
