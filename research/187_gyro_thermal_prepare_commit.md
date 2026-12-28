# 187: 発行budget一体化と期限付きprepare/commitの分離

2026-12-29 JST。開始main 7af746b2b0538166c821e748a9cc1a3ab2ab078b。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#185/#186、実owner lifetime/retained pose/slot/latch/snapshot/外挿/use budgetを確認。今回は実C++統合の前に、#185のcheck後gapを解消する短いcommit契約を具体化する。方針・本番・既存header・CI変更なし。

## 問いと提案
実predictRetainedThermalPoseはslot.readと外挿の後にticketと予測値のみを返す。#186のposeUseBoundは正しい発行budgetと端点rateの結合を呼び出し側に要求する。信頼済み発行者がowner/ticket/予測値/発行budgetを一つの不変envelopeとして生成し、利用者による個別再stampを禁止する。別bootは対象外。元addedBoundは保持するためbudgetだけを縮めても元誤差上限は消えないが、payloadとbudgetを同時に差し替える反例は残る。認証や悪意あるコードに対する防御ではない。

1. owner直列化のもと、現行保持slot、現在budgetと非再利用policy revisionをコピー。owner/ticket一致を検査。重い数値処理は外で行う。
2. prepare時刻Pと許容commit上限Uを定め、#186の誤差上限をUで評価。Uまでのgyro/thermal/発行・現行budget期限も検査する（既存時刻情報からの将来期限の算術評価であり、将来のslot状態を保証しない）。h,d>=0、非負上限のもと#186 boundはdに単調非減少。Uの加算はoverflow検査。予測姿勢のtargetは変えない。
3. commit時に同一ownerの直列化点で実時刻Cを取得し、P<=C<=U、現行retained ticket全4項目、owner、現行slot.read(C)、policy revisionを再照合。通常advanceで同じ保持標本が残る場合は許容、置換/失効/owner再構築/設定更新は棄却。revisionは更新ごと増加し、枯渇時fail closed、ABAを許さない。緩和でも保守的に再prepareする。複数コアでは同一排他/ownerで照合と短い非ブロッキングcommit（例: 制御指令mailboxのpublish）を線形化。任意callback、姿勢積分、待機、FreeRTOS APIをspinlock内で実行しない。mailboxの受理と物理出力は別の時点で、後者の遅延は別途評価する。
4. 失敗は新規出力なし。必要なら安全なアプリ固有フォールバック。期限付きtokenは旧slotを復活させない。現行policyの更新・invalidateがcommitと同じ順序付けに参加する必要がある。

## V8合成モデル
tests/clone_pose_prepare_commit_model.js をV8で実行。固定軸・倍精度、実C++やRTOS未実行。3速度×3h×2prepare遅延×3slack×5実遅延×2発行e×2現行e×2gyro期限×2thermal期限×10イベント。イベントはnone/通常advance/置換/gap/owner再構築（同一ticket衝突）/policy厳格化/緩和/ABA/thermal stale/時計逆行。事前のみ方式のcontract違反には安全であり得る保守的な拒否も含まれる。physicalOrFreshnessViolationsもモデル上の識別・鮮度・数値上限違反で、実機事故率ではない。個別条件省略数は独立対照で合算不可。独立定角加速度4端点の角度誤差比較も実行。結果:
```json
{
  "counts": {
    "cases": 43200,
    "issued": 43200,
    "prepared": 36000,
    "committed": 3696,
    "ordinaryAdvance": 1848,
    "naiveAccepted": 39600,
    "naiveContractViolations": 35664,
    "naivePhysicalOrFreshnessViolations": 22545,
    "missingRevisionViolations": 5544,
    "missingDeadlineViolations": 6000,
    "missingOwnerViolations": 1848,
    "missingTicketViolations": 1704,
    "rejectedAfterPrepare": 32304,
    "guardViolations": 0,
    "truthChecks": 14784
  },
  "byEvent": {
    "none": 1848,
    "advance": 1848,
    "replace": 0,
    "gap": 0,
    "reinit": 0,
    "tighten": 0,
    "relax": 0,
    "policyABA": 0,
    "stale": 0,
    "clockReverse": 0
  }
}
```
実際の排他・時刻取得・物理commitを模擬したわけではなく、イベント後の論理直列化点を仮定したモデル。prepareの未来時刻でのreadは現行snapshotの期限算術をモデル化しただけ。任意3D軌道、float32丸め、実上限の妥当性、revision管理実装は未確認。

## 資源試算
#184/#186 PC報告値: owner付き予測80B + budget24B = 104B（今回再測定なし）。準備時に現在policy revision8B、P/U各8Bを同梱する案は128B、保持1件あたり+48B。実ABI・stackは要計測。既存snapshot96Bをcommitで再readする単純案は1kHzで96kB/sのコピー、専用metadata APIによる削減は次の候補。画像バッファ追加0。数値ゲートはO(1)、commit側は整数比較と固定長readのみ。例えばprepare 500cycle、commit 200cycleと仮定し両方1kHz、240MHzなら片core0.292%、2core合計0.146%。lock待ち、コピー、OS、出力実行は別。数値処理を排他区間外に出す理由は他コアやカメラ割込の遅延削減であり、実測は未実施。Uが長いと利用遅延誤差が大きくなり採用率が下がる。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7af746b2b0538166c821e748a9cc1a3ab2ab078b/include/clone_pose_use_budget.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7af746b2b0538166c821e748a9cc1a3ab2ab078b/include/clone_thermal_retained_pose.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7af746b2b0538166c821e748a9cc1a3ab2ab078b/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7af746b2b0538166c821e748a9cc1a3ab2ab078b/include/clone_thermal_owner_lifetime.hpp
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html （2026-12-29検索、SMPの短い排他、固定SDK照合未実施）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （同日確認、公称240MHz、カメラ最大30fps）

次: 発行budget付き実C++envelope、実slotのmetadata/retained ticket照合、非再利用policy revision、期限付きcommitを小さく実装しホスト回帰。実型181/184、183 park/queue退役、161回帰、実nominal、CI/ESP32ビルド/実機計測は残る。ローカルgit DNS失敗、GitHub連携で原文を確認。今回はモデルのみ実行。
