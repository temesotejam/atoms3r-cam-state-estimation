# 188: 予測利用policyの非再利用revisionと再構築隔離

2026-12-29 JST。開始main 9c64b6480118d83ce54555050e77ca0b0f09d045。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#187、実retained pose/slot/latch/snapshot、owner lifetime/use budget/外挿を確認。基本方針・本番・既存header・CIは変更しない。#187の全面統合より先にpolicy revisionの寿命契約を小さく実装する。

## 問い・設計
policy局所カウンタが再構築時に1へ戻ると、同一owner・同一ticketの古いprepareと新しいpolicyのrevisionが衝突する。設定値A→B→Aも値の一致だけでは途中の変更を検出できない。既存OwnerLifetimeCounterを同一bootのsupervisorで保持し、ownerと全policyインスタンスのID発行に共有する。PoseUsePolicyは参照を保持し、成功した設定更新ごとに一意なhandleを発行（同値更新も含む）。PosePolicySnapshotにprivate revisionとbudgetを一体保持し、budget()は値コピー。captureは外部直列化下で行い、数値評価は外で行う。isCurrentは現行revision照合だけ。無効な設定要求は拒否し旧設定を維持、正当な更新でID枯渇ならcloseしfail closed。close/reopenとpolicy再構築でも同じcounterならID再利用なし。別counter/bootでの衝突、共有counterの再構築、悪意あるメモリ書換えは対象外。現在policyに合うだけではposeのowner/ticket/期限は保証されず、単独で制御出力を許可してはならない。誤差上限の妥当性・物理出力のタイミングも別問題。

## ホスト検証
実4依存headerを開始mainから取得し、ローカルGit DNS失敗のため転記後git hash-objectで照合:
- clone_thermal_owner_lifetime.hpp 64758c50c9bbcb13a99a7cb290474f44c2673047
- clone_pose_use_budget.hpp 9c0a7b5ed6289dfda69dfc821e4ff78ae6b34fc1
- clone_pose_extrapolation.hpp 5653ecf6a6c15917ae7cfb4e416cba74698ddd00
- tilt.hpp 94f05cf1b9e693500867fb9caddfbe74885fafbd

テストはC++11 g++ -Wall -Wextra -Werror -O2、ASan+UBSan（-g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie）双方PASS。再現: g++ -std=c++11 -Wall -Wextra -Werror -O2 -Iinclude tests/clone_pose_policy_revision_host.cpp -o /tmp/policy && /tmp/policy
8bit counterを使った255発行の三角比較32640件、旧snapshot32385件全拒否、無効設定510試行で現行維持、枯渇後全255拒否、同一bootのpolicy再構築と別policyの旧snapshot拒否。実外挿・poseUseBoundでh=0/1/5ms、d=0/1/5ms、event=変更なし/同値更新/厳格化/ABA/close の45条件は数値prepare45、policy認可9、旧policy拒否36。ここでcommittedはpolicy照合の試験カウンタ名で、実slot・mailbox・物理出力commitではない。実3D姿勢型の外挿だが、真値との角度誤差比較は今回未実施。実slot/realtime時計/RTOS/CI/ESP32-S3未検証。

## 資源
PC sizeof: policy snapshot 32B（budget24+revision8）、policy 40B（counter参照込み）、共有uint64 counter 8B（既存共有なら追加なし）。準備snapshot1件32B、他の予測payloadやstackは別。動的確保なし、追加画像バッファ0、revision照合O(1)、浮動小数点演算なし（設定入力検証とprepare数値評価は別）。仮に100cycle/照合、1kHz、240MHzなら片core 0.0417%、2core合計0.0208%。ロック待ち、転送、OS、数値評価を除く仮定でESP32実測ではない。設定更新頻度を抑えれば同値再設定による再prepareを減らせるが、同値最適化の採用は保留する。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/9c64b6480118d83ce54555050e77ca0b0f09d045/include/clone_thermal_owner_lifetime.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/9c64b6480118d83ce54555050e77ca0b0f09d045/include/clone_pose_use_budget.hpp
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html （2026-12-29確認、SMP spinlock、固定SDKとの版照合未実施）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （同日確認、公称240MHz dual core）

次: 187の実retained slot/ticket/owner付き発行envelopeと期限付きcommitへ今回のpolicy snapshotを接続する。policy判定とslot照合・出力を同一直列化点で実施し、時計取得と物理出力の遅延を区別する。181 real mode/184実snapshot、183 park/queue退役、161回帰、CI・ESP32ビルド・実機は残る。
