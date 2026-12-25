# 115: ACK timed worker C++ adapter
2026-12-25 JST。開始main 56e76b74fa26d98e7881ff56d8b7d85bd8f149c4。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、114、実pump/wake/期限/owner transportを確認。114 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51761771581 。

## 問い・一次資料
114の再試行時刻まで通知非依存待機を既存C++契約に接続できるか。失敗した送信完了時刻から期限を更新し、遅い起床で過去の期限を追いかけて連打しない。単一worker/単一in-flight、ACKまでbank再利用禁止は既存のまま。
- ESP-IDF v4.4 ESP32-S3 FreeRTOS API: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （タスク通知、Blocked、vTaskDelay）、https://docs.espressif.com/projects/esp-idf/en/v4.4.1/esp32s3/api-reference/system/freertos.html （相対tick待機）。2026-12-25確認、上流commit未固定、外部コードコピーなし。
- 同一開始commitの include/clone_worker_pump.hpp / clone_pipeline_wake_worker.hpp / clone_wake_deadline.hpp / clone_owner_transport.hpp。

## 実装
CloneAckRetryはuint64_t期限1個（0=非active、MAX=故障）。期限前はpumpに入らない。期限到達後も1回だけ送信。失敗完了後の時計からintervalを加える。成功時は期限解除し、既存の公開後通知・通知失敗時の非再送を維持。時刻は単調であることが前提（失敗処理内の逆行と加算overflowは棄却、呼出間の逆行は未検出）。0間隔と不整合はfault。fault時もACK/worker bankを破棄しない。呼出側は診断して有界待機・協調停止・安全な復旧手順へ移る必要があり、faultを即時再呼出ししない。
cloneTimedWaitはpending中に通知非依存の有限tick待機、非pending中は通常通知待機を選択。早期起床は絶対期限を再検査。cloneExecuteTimedWaitはvTaskDelayまたは既存cloneWaitWakeへ接続する薄いtarget用adapter（未ビルド・未実行）。通知bitを待機前に消去しない。停止要求は有限capごとに確認できる設計だが実際の停止/再起動/復旧処理は未実装。停止後もACKのdrainを必要とする。scheduler遅延による停止時間の保証なし。

## ホスト検証
git直接接続はDNS失敗。既存4ヘッダを取得結果から転記しgit hash-objectで全て開始commitのblob SHA一致を確認。g++ 14.2.0 C++11 -O2 -Wall -Wextra -Werror、および-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pieで実行。各PASS: 2424条件（4間隔×101失敗数×3遅延×2通知成否）、123624送信試行、242400期限前拒否、別途0間隔/overflow/逆行/不正cap。fake mailboxは各送信37us、画像処理123us、合成時計。遅延0/1/10000us、retry 500/1000/2000/5000us。全条件で画像処理1回・成功後の送信0・成功時通知1回・期限前の送信0。実RTOS並行試験でない。新規ホスト試験をCIに追加。114 CI成功は今回のC++の成功とは別。
再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_timed_worker_host.cpp -o /tmp/clone_timed_worker_host && /tmp/clone_timed_worker_host
新規ホスト試験blob 9755c01a6921957865e3af90375a299e37e3a6c2、header 88dfc95717f334d6b9bd931c3fe7866b8a83dc46。

## 資源と遅延
ホストsizeof CloneAckRetry=8B。追加画像0B、浮動小数演算0、動的確保なし（adapter自体）。実stack/CPU未測定。2ms間隔で失敗送信に37usかかる仮定なら最大約491回/s（処理中の実測ではない）。240MHz×2でgate1回1000cyclesを仮定すれば500回/sの追加は全体0.1042%（OS/送信/待機を除外）。1kHz tick・cap2の仮定で、停止確認機会は待機要求最大2tick＋scheduler遅延。画像観測の壁期限は従来と同じであり、遅れたACKはownerで棄却。精度効果は未測定。2msは比較候補のまま。
次: 実worker loopに接続し、fault時の有限待機/診断、協調停止とACK drain、target smokeと実測、owner期限優先処理、高周期姿勢予測、長時間3D評価。基本方針・既存firmware設定は変更しない。
