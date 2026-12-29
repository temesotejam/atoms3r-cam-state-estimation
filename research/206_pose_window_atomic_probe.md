# 206 実PoseWindowSplitのtarget ABI・命令列診断
2026-12-30 JST / 開始main 4e314b4f8d03f024bbe26cba41bc255125a4cd65

## 問いと前提
#205の32bit atomic×2は、固定されたESP32-S3ツールチェーンで実際にどのようなコードになるか。README/AGENTS/PROJECT_POLICY/TINY_NN、索引、#205、実header/test、platformio.ini、CIおよび既存cross-core診断を確認。#205最終コミットは索引のみでCI対象外。実C++更新のpush run 52562386588, 52562392996 はともにcompleted/successを確認。
一次資料: GCC atomic builtins https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html （always_lock_freeはコンパイル時判定、is_lock_freeは実装次第でruntime呼出し）。ESP-IDF memory types https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/memory-types.html （通常の静的変数は内蔵DRAM配置、設定・実際のリンク結果は別途確認）。M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM 。外部コードの転用なし。

## 実装
src/pose_window_atomic_probe.cpp: #205の実型PoseWindowSplit<100,50>を変更せず使用する独立smoke。GCC noinline/nocloneのC linkage wrapperでrecord/readを逆アセンブル時に特定。50窓×100予定枠、各窓1欠落・1late・1reject・1unknown・1stale・95freshを与える。過去窓、初期、範囲外の拒否も確認。単一タスクで実行、並行処理/WCETの証明ではない。対象でsizeof/alignof、GCC always32、実型lockFree、機能成功をSerialへ1回出力する。動作中に繰り返しログしない。元の実装・通常firmware・各比較環境は保持。
PlatformIOの独立env pose-window-atomic-probe、CIのhost smokeおよびtarget build/linked ELFのwrapper命令列とobject全体のrelocation付き逆アセンブルを追加。CIはsymbol存在を検査するが、lock-free/WCETを自動認定しない。wrapperから別関数へのcallも追跡が必要。対象側のbin/elf保存は既存artifact機構を使用。

## ホスト実測・コード生成
Linux x86_64、GCC 14.2.0、C++11 -O2 -Wall -Wextra -Werror、別途 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer。通常・sanitizerともfunctional=1, sizeof=32, align=4, always32=1, lockFree=1。4950 record、50窓読取と旧窓/初期/範囲外検査。通常binaryのnmサイズはrecord 282B、read 195B、objdumpで両wrapperにcall/lock/fence命令を検出せず（x86_64に限る）。ソースblob 1f0f73a89be874249864e03733ba694f023696a9、header 1c3732fd35f97109c8f5b218948f2f99651691aa がGitHubと一致。
実機実行・実ESP32-S3ビルド・逆アセンブルは未確認。ローカルにPIO/Xtensa toolchainなし、github.com DNS解決失敗。GitHub connectorで変更を保存。新CI run 52573513966 は確認時queued。

## 資源・次回
本probeのledger RAMはPC実測32B、画像0B、heap確保なし（Arduino基盤は別）。統合時に2型なら64BはPCからの推定。400Hz+1kHz、各100ms窓で2 store/worker、readerが両workerを10Hzで2 loadずつならstore40/s、load40/s。atomic各50～200cycle仮定のみで4000～16000cycle/s、dual 240MHz比0.00083～0.00333%（record/decode/OS/競合を除く）。精度への効果は測定していない。
次回: 対象CIで実際の命令列/ABI・call先を確認。既存cross-core診断はok==false時のlateが旧late集計に含まれないため、新telemetryでは共通slot/finish<=deadlineにより論理成否とは独立分類する。synthetic sampleを物理観測のfreshと混同しない。最終slot欠落で窓reportが無い場合もunknown扱いを維持。基準環境を残しtelemetry-only接続、長時間epoch・最低視覚頻度・leaseは別問題。基本方針・本番制御変更なし。
