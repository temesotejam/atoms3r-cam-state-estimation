# 207 共通時計による期限・品質分離のtelemetry-only接続
2026-12-30 JST / 開始main 5606c3f91f2aa64ad423888e84828f3e110d8f38

## CIと対象命令列（公開されたCIログの実確認、実機実行ではない）
README/AGENTS/PROJECT_POLICY/TINY_NN、索引、#206、実split header、cross-core/camera load、PIO/CIを確認。#206 CI run 52573513966 の取得30 jobs全success、対象job 162671516192。https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52573513966/job/162671516192
固定toolchain-xtensa-esp32s3 8.4.0+2021r2-patch5、objdump 2.35.1.20201223。対象probe全体のlink報告 RAM 18868B/327680B、Flash 265277B/3342336B（ledger単体ではない）。
linked ase_probe_record 0x4200171c は通常の32bit load/storeとmemw、外部callなし。ase_probe_read 0x420017ec は2 loadとmemw、callx8一箇所あり、object relocation 0x14 R_XTENSA_ASM_EXPAND memset に対応（report初期化）。対象wrapperにatomic library call/CAS命令は見当たらないが、memset本体・実時間・lockFree runtime出力・対象sizeofは未確認。PC命令列と異なりbarrierがある。artifact 18166113469 は存在を確認、ZIP本体未取得。
一次資料: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （遅延callback・skip設定・単調us時計）、https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html 、https://docs.m5stack.com/en/core/AtomS3R-CAM 。外部コード転用なし。

## 実装と限界
従来5比較envを維持し、no camera / scan core1のtelemetry-only envを追加。実split型を共通firstUs・k・finish・deadlineで駆動し、400Hzは40枠、1kHzは100枠、いずれも50窓。ok=falseでもfinish>deadlineならLate、期限内棄却はReject、期限内成功も合成姿勢のためUnknown（物理freshではない）。旧統計を変更せず、lateAll=旧late+lateReject、reject=timelyReject+lateReject等を終了後検査。末尾枠欠落で公開されない窓はunreportedと数え、正常としない。完全欠落窓/末尾欠落窓の個別欠落数はledgerから復元しない。100ms境界の新たなタイマーなし、記録は既存finish後なので自分の追加時間はその枠のresponseから除外（後続枠への影響は残る）。追加mutex、画像コピー、動的確保なし。片workerだけが集計し、supervisorは既存completion後に読む。カメラへのfeedback/admissionはまだ接続しない。診断専用、通常firmwareと基本方針は変更しない。

## 実ホスト回帰
Linux x86_64 g++ C++11 -O2 -Wall -Wextra -Werror と -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie。実header blob 1c3732fd35f97109c8f5b218948f2f99651691aa と一致。2窓×4枠、各枠5状態の全390625条件を通常/ASan+UBSan各PASS。全合成条件を通算した旧lateに含まれないlateReject 625000件、未公開窓156250件（分布仮定なし、実機率ではない）。不正slot/duplicate拒否も検査。PC sizeof=64B（ledger32B＋8 counter32B）、2 worker128B推定、追加画像0B。テストのblob 410f135514410c4fde18cafe39d40d00be480d65、新header 2efe13b2facbfeb25478a11decd55c9b7e76cf2d。
最大1400 observe/sと20 owner read/s。observe一回100～400 cycleと仮定するとdual 240MHz比0.0292～0.1167%（owner read/OS/cache/memw競合除外、実測ではない）。精度改善は主張しない。新規target buildと実機未検証。

次回: 新CI、telemetryオン/オフの同条件比較手順と対象RAM、末尾欠落を明示的に閉じる設計、独立camera readerへの窓状態公開、最低視覚観測頻度/lease境界・長時間epoch。実機接続なし。
