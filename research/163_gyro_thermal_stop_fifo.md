# 163: 温度付き固定FIFOと停止ACK境界

2026-12-27 JST。開始時の直近記録162は44f3b7ac04350bbaa0e4fc2f321cbb10bf744ed8。mainのREADME/AGENTS/PROJECT_POLICY/TINY_NN/研究索引、135/162、実thermal ingressとhistory、161のowner回帰を確認。基本方針・本番・CIは変更しない。

## 問い
満杯による末尾欠落と、別世代または別停止要求の遅延ACKを区別できるか。FIFOが空であるだけではproducerの停止証明にならない。停止ACKは最後の取得試行（最後の成功送信ではない）のseqと単調時刻を持ち、送信試行完了後に発行し、producerは再開許可までqueueに触れない契約とする。取得成功時の試行時刻はrecord.stampと同じ時刻定義を使う。失敗試行にも非zeroの単調時刻を割り当てる。試行0件の場合のみseq/stampとも0。

## 実装
include/clone_thermal_stop_fifo.hpp: #135の固定FIFO方式をRecord型へ一般化した独立候補。16件を想定、drop newest、短いlock、動的確保なし、clearなし。#162のCloneThermalImuRecordを型引数、CloneThermalImuIngressをcheckの引数にできる設計。owner専用の停止fenceは単調nonce、epoch一致、ACKのseq/stamp整合、queue空、tailComplete、最終受理時刻一致を確認。実際に同期済みACKを受信した後だけcheckを呼ぶ。lastAcceptedStampは受理成功時にownerが更新し、新epochで0にする（rebase seed時刻ではない）。
待機、異世代/異要求、末尾欠落、readyを区別。readyは過去の中間欠落、物理IMU FIFO損失、停止中の欠落、姿勢の妥当性を証明しない。再開時は停止期間の連続性が証明できなければ最初の新標本をbrokenにするか、別途再初期化/品質低下を適用。finishはnonceを閉じるだけで再開許可・fault解除ではない。停止通知の通信、timeout、実producer park、公開snapshot無効化、画像側ACKは未接続。nonce/seqはwrap禁止。時刻比較は整合検査であり、外部フラグ/ACKの信頼性を保証しない。

## ホスト実行済み
g++ Debian 14.2.0、C++11 -O2 -Wall -Wextra -Werror -pthread、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer。通常/ASan+UBSanともPASS。
- 取得試行0..32件×drain予算0..16=561条件、3077停止境界check/回。異nonce/epoch、FIFO残存、末尾欠落、時刻不一致、nonce再利用拒否を確認。
- 2ホストthreadで各100000送信試行。通常49106成功/受信、san32成功/受信、残りは満杯棄却。順序、時刻、payload、収支をassert。burstとOSスケジュール依存の結果で400Hz実機drop率ではない。TSan未実施。
- PC sizeof: ABI模擬record64B、16件queue1072B（std::mutex込み）、fence24B、ACK32B。実thermal history/ingressはリンクせず、tailCompleteと同じ契約を持つfixtureで試験した。実ACKの並行転送は試験していない。
- ローカルgit hash-object: header 522c2b89988e7947427e3da403e0ae36677b9e1f、test ed69f6a70400db94514ee704180f9c38d160e4ed。main再取得で一致。
- ローカルgit接続DNS失敗。161 test本体とownerヘッダは確認したが、依存全体の取得・ビルドは未実施。新規コードはGitHub connectorで書き込み。

## 資源・精度
標本領域16×64=1024B、indices8B、lock/整列別、fence/ACKは上記PC値。32件なら2048B標本領域。400Hzの各send/receiveを1000cyclesと仮定すると800kcycles/s、240MHz×2合計0.1667%、片core0.3333%。16件の理想drain（receiveのみ）は16000cycles=66.7us、history処理、spin待ち、OS、通信除外。実測CPUではない。容量16の周期換算は200/400/1000Hzで80/40/16ms、履歴16点の時刻spanは75/37.5/15ms。空queue・周期一定の理論値で保証ではない。画像追加0B、NN不要。姿勢精度は未評価。停止20ms・角速度100deg/sを未観測とした場合の回転量は2deg、誤差保証ではなく停止を無条件に補間しない動機。

## 一次資料
- ESP-IDF v4.4.7 ESP32-S3 FreeRTOS: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html （task affinity/SMP/静的キューのAPI確認、実対象ビルドは未実施）
- ESP-IDF FreeRTOS overview: https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/freertos.html
- #162 ingress: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/44f3b7ac04350bbaa0e4fc2f321cbb10bf744ed8/include/clone_thermal_imu_ingress.hpp
- 新実装 commits 3c5ddf7f0c5f51bebe84c46c457234b2fc4960e3 / b37d751cad36490f4aae243f2b7964b1dedbb0f7。

次: 161の実回帰と新FIFOの実thermal ingress接続回帰を優先。停止ACKの実FreeRTOS同期、timeout/parkと再開broken伝播、旧snapshot無効化、同時欠測、CI/ESP32-S3ビルド。実機未接続。
