# 135: 固定容量C++ IMU入口とsingle-owner履歴接続

2026-12-26 JST。開始main 590ca437a011617db2c9c6f4433597d464f648e8。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、134、実history/live output/既存lock/CIを確認。基本方針、本番、履歴16件は変更しない。

## 問い
独立取得タスクからの有界FIFOで満杯・不正値・resetを扱いつつ、既存CloneGyroHistoryの欠落区間を確実に拒否できるか。134のJS設計を小さなC++段階へ移す。

## 実装
clone_imu_ingress.hpp: 固定容量、drop newest、単一producer・単一owner、各操作1件コピーと短いlock、動的確保なし。producerは取得ごとに連番を進め、send失敗時に同一番号の再送をしない。hardware FIFO損失の未知区間はbrokenまたは協調epoch reset。ownerのみreset/pushし、連番欠落・明示brokenを履歴の区間末端へ伝播。旧/未来epoch、重複/逆順seq、不正時刻/非有限gyroを拒否。未来epochを自動採用しない。無効な新規標本の拒否でlastSeqを進めない。drain上限は拒否も含む。reset時はFIFOを強制消去しない（残存epochは予算内で棄却）。lifecycle/公開mailboxとのreset協調とproducer側の連番発行はまだ未接続。最後の標本が欠落し次がない場合、欠落を即時検知できないため鮮度制約が必要。history advanceでgapを検出しても融合状態の再初期化・再同期は別問題。

clone_imu_ingress_freertos.hpp: 既存CloneCaptureTagSpinLockを再利用する独立lock alias。task context/internal RAMのみ。tick待ちなしはlock-free/待ち時間上限保証ではない。FreeRTOS標準static queueとの比較は今後。

## 実行結果（PC）
g++ 14.2.0、C++11、-O2 -Wall -Wextra -Werror -pthread、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -pthread。実historyのblob cfaa07070c1a7eaca8fa969a060c884228782940 と一致するローカルコピーを使用。通常・ASan/UBSanともPASS。
- 17×41×8=5576条件: backlog、追加到着数、drain予算の組合せ。16件容量固定。収支、予算、欠落伝播をassert。
- 400Hz想定の17番欠落、16→18の5ms区間はmaxGap7ms未満だがhistory.advanceがgapを返しcallback 0件。18→19はok。非有限値/重複/時刻逆行/明示broken/旧未来epoch/予算0も確認。
- 実2ホストスレッドで100000 send試行: 通常30270受理・69730満杯棄却・30270受信、san 44451受理・55549棄却・44451受信。順序・一部payload・収支をassert。飽和burstであり400Hz実機drop率ではない。TSan未実施。
- sizeof(record)=40B、16件queue=688B（mutex含むPC ABI）、owner=16B。target ABI未計測。CIへ同一ホスト試験追加、実行前。

## 設計資源
16×40=640B標本、8B indices、16B owner、target lock/整列別。32件なら1280B標本。画像追加0B。400Hz各send/receive 1000cycles仮定では800kcycles/s=デュアル240MHz合計0.1667%（片core換算0.3333%）。8件drainのqueue操作だけなら片core33.3us、空判定追加・history push・spin競合・OS/センサ通信除外。16件は空から40msの周期換算であり安全保証ではない。履歴16件は400Hzで37.5msしか保持しないので35/60ms遅延の全条件に対応しない。履歴容量の決定は実測後。

## 一次資料
- ESP-IDF FreeRTOS overview: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/freertos.html
- ESP-IDF v4.4.7 ESP32-S3 FreeRTOS: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html
- 上流queue原典: https://github.com/espressif/esp-idf/blob/v4.4.7/components/freertos/queue.c （この回では原典全文の監査未実施）
- 実history: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/590ca437a011617db2c9c6f4433597d464f648e8/include/clone_gyro_history.hpp

次: 新CI確認、独立producerと実FreeRTOS owner診断へ接続（別core 200/400Hz→200Hz、連番、欠落、epoch協調、backlog、期限、queue時間計測）、実機未接続。長時間雑音付き3D融合とIMU単独比較は継続課題。本番・姿勢精度・実機負荷未検証。
