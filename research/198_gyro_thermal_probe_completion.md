# 198 両worker終了後の単一ログ出力と測定完全性
2026-12-29 / parent d7ea3d6fc8def3b4967336be87fc631a17f590e3

## 問いと既存CI
400Hz producer / 1kHz consumer の5秒診断において、先に終了したworkerのSerial出力が遅いworkerの最後の周期を乱さないか。#197 mainのCI run 52479549932は全27 job success（cross-core targetを含む）。実機結果ではない。
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52479549932

## 実装と契約
従来は各workerがtimer stop直後に自分でSerial出力し、timer create/start失敗も即時出力していた。setupのtask生成ログも開始後に遅れる可能性がある。今回はreportを静的な2領域に分離、各workerが単独で書き、timer stop後に最終時刻/stack等を記録して完了bitをacq_rel fetch_or。workerはmark以降report/lock統計を書かない。生成に失敗したtaskのbitはsetupが代わりに公開。Arduino loopはacquire loadで両bit確認後に一度だけ順序付き出力する。RMWが先行releaseを取得し後続releaseへ伝え、両reportの普通の書込がreaderにhappens-beforeする。完了maskはboot中一回限りでresetしない。割込みから使わない。停止失敗はworkersOk=0、生成/開始失敗はstage/code、正常時はslots=claimed+skip、claimed=ontime+late+rejects、hist count=claimed/locksを出力で検査する。outputUs >= max(finishUs) がログ上の確認条件（単調時計前提）。task未完了のままなら出力しない、timeout/強制退役は別契約。実行中に一方が失敗した場合、他方の結果も正常な2core比較とは扱わない。停止後のcallback参照保護のためtimer/taskは今回も解放しない。callbackは通知だけ。完了はOS task退役証明ではない。
C++11 memory model draft N3485 [intro.multithread], [atomics.order] https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2012/n3485.pdf
ESP-IDF v4.4.7 timer API https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html
Espressif task priority/CPU yield https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/performance/speed.html

## 検証・資源（区別）
PC g++ C++11 -O2 -Wall -Wextra -Werror -pthread、ASan+UBSan -O1 -g -pthreadともPASS。実completion headerで2000順序試験（先行worker交互、重複mark、範囲外mark、片側でreadyしない、後続の値をjoin前に取得）と4 task生成組合せ。2並行writerを含む生成組合せは各1回であり網羅的な競合検証ではない。gate sizeof 4B（PC実測）。ホスト実行対象のblob header edbea35713396ab6cc5c178c3274019d709ee8d2 / test c48a92d7cd80c8c9bd25beddd01e830f30a82967。CIに同試験を追加。実target integrationは未ビルド/未実行。
各reportはuint64 14個=112B、hist 128B、他の32bit級フィールド概算16B、ESP32 ABIで約256B x2=512B静的、gate約4B（paddingは実buildで確認）。既存stack 2x4096Bは維持、以前stack上にあった統計を移すが確保stackを減らさないので静的RAMは増える。画像buffer追加0B。周期処理中に追加atomicなし、終了時のRMW最大2回/5秒、loopの既存1000ms delayごとにacquire load。仮に各100cycles、2RMW+最大6load/5sなら480MHz合計0.000033%程度（スケジューラ/キャッシュ/出力/既存delay除外）。実CPU時間ではない。出力を遅いworker終了まで延期するため、アプリSerialが測定周期に重なる経路を構造上なくすが、他のOS/driverログやtimer通知の干渉は保証しない。姿勢誤差や物理効果を改善したとは主張しない。
従来の先行出力と後続測定の重なり上限は min(出力所要時間, max(0,後続終了時刻-先行終了時刻))。例えば終了差2ms、出力10msなら最大2ms重複（1kHz周期2枠相当の時間、欠落数ではない）、今回のアプリ出力は0ms（契約上）。USB CDCは115200設定でもUART転送時間とはみなさない。

## 次回
#198 CI/target static RAM確認。共通時刻格子に対するtimer位相・capture→commit時間を追加し、既存camera diagnosticとの独立比較（取得のみ/共有画像走査）に進む。実機・RTOS挙動・TSan・CPU時間・カメラ併用・姿勢精度未検証。基本方針・本番ファームは未変更。
