# 190: 保持姿勢・設定・期限を一体化したC++利用transaction候補

2026-12-29 JST。開始main f001ed20ff41369c42b82a8df6fe8f16e2ef8a37。README/AGENTS/PROJECT_POLICY/TINY_NN、索引、#187–189、実slot/latch/owner/policy/use bound/snapshot/外挿を確認。既存API・基本方針・本番・CI変更なし。

## 設計
- capture: 直列化下で信頼済み現行owner、保持snapshot、設定revisionとbudgetを一緒に取得。
- prepare: ロック外でPへ外挿し、絶対期限Uまでのgyro/thermal鮮度とposeUseBoundを検査。Pはcapture以後、UはP以後。加算overflowを回避するためUは絶対時刻で渡す。発行budgetと現行budgetを差し替えない簡潔な案として、設定変更があれば常に再captureを要求する。
- commit: 同じ直列化点で現行owner、policy、P<=now<=U、matchesRetainedを照合し、固定長mailboxへコピー。正常advanceを許容し、置換・gap・旧owner・設定の同値再設定も拒否。角度計算・RTOS API・任意callbackはcommitに含めない。
- private Capture/Preparedは個別のbudgetやrateの改変を防ぐが、悪意あるコードの認証ではない。supervisorが現行ownerとslotの対応を保証し、同一boot時計を使用することが必須。失敗時出力不変は旧mailboxの無効化と異なる。再利用は期限内で許容する。物理出力、exactly-once、mailbox退役、commit処理時間分の余裕は別途設計する。

## 検証
tests/clone_pose_use_transaction_model.js をV8で実行（整数タイミングモデル、C++とは独立）。3開始時刻（UINT64_MAX近傍を含む）、gyro/thermal各3期限、3 slack、8イベント、6利用遅延。結果:
```json
{
  "cases": 3888,
  "prepared": 2448,
  "accepted": 222,
  "advance": 111,
  "bad": 0,
  "withoutDeadline": 228,
  "withoutRevision": 222,
  "withoutOwner": 111,
  "withoutTicket": 333
}
```
対照の検査省略件数は重複あり・実機発生率ではない。数値誤差モデルは既存#186を再利用する設計だが今回のJSでは数値ゲートを実行しない。実型を使用するC++回帰を追加したが未ビルド。ローカルgitはDNSで失敗しconnectorで取得・書き込み。再現候補:
```sh
g++ -std=c++11 -Wall -Wextra -Werror -O2 -Iinclude tests/clone_pose_use_transaction_host.cpp -o /tmp/pose-use && /tmp/pose-use
node tests/clone_pose_use_transaction_model.js
```

## 資源・精度
既存PC報告サイズからの概算: Capture 96+32+8+8=144B、Prepared 8+32+32+40+8+4=124B（8B整列なら128B）、mailbox 32+40+16+4=92B（同96B）。sizeof/stack実測なし。画像追加0、動的確保なし。commitは定数時間整数照合と固定長コピー。1kHz・200cycleと仮定すれば片core 0.0833%、2core合計0.0417%、ロック待ち・時刻取得・コピー時間の実測なし。期限Uまでの誤差を保守的に評価するためU延長で採用率低下。角度精度の新規実測なし。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/f001ed20ff41369c42b82a8df6fe8f16e2ef8a37/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/f001ed20ff41369c42b82a8df6fe8f16e2ef8a37/include/clone_pose_policy_revision.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/f001ed20ff41369c42b82a8df6fe8f16e2ef8a37/include/clone_pose_use_budget.hpp
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html (2026-12-29確認、短いSMP排他区間、固定SDK照合未実施)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (公称240MHz dual core)

次: 実C++型でコンパイル・回帰、mailbox消費時の再検査と物理効果までの時間余裕、owner/slot結合、実RTOS・CI・ESP32-S3・実機計測。
