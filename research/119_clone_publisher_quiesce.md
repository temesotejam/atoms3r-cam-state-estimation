# 119: 共有カメラを停止せずに姿勢推定subscriberを退役させる
2026-12-25 JST。開始main 799fda50f0ffcc36346fa6a4a17a2d268d2baab9。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、109、118、capture tag/pending/dispatch/transaction、static capture queue、wake adapter、owner_queue_smokeを確認。118 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51790958195 。実機未接続。

## 問い・既存コード監査
停止時に tag gate の readyToConfigure() を publisher 終了と見なせるか。include/clone_capture_tag_gate.hpp (blob 4774b9acefa65101694018fcd26e46683a3f374c) は finishCapture で flight_=false にしてから valid notice を返す。src/owner_queue_smoke.cpp も finish の後に captureQueue.overwrite を呼ぶ。include/clone_capture_freertos_queue.hpp (675779d41d7f6d2190ee5bc0a19df17d2e002620) は静的長さ1の overwrite queue、寿命中の teardown 禁止。include/clone_event_wake.hpp (4d314f52dafd025633f050aa62d6931c0eb8b9c2) は publish 後に notify。109は旧tag通知の棄却を既に認識しているが、今回は通知先/queueの寿命が対象。finish後・overwrite前、またはoverwrite後・notify前でownerが停止し、queue/TCBを再利用すれば旧publisherがアクセスし得る。タグ検査だけでは防げない。118のworker quiescentもcamera producerを保証しない。

一次資料: ESP-IDF v4.4.8 ESP32-S3 FreeRTOS https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32s3/api-reference/system/freertos.html (task handle, static queue, notification)、ESP-IDF v4.4.5 SMP https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html (cross-core deletion, spinlock)。M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz×2, camera最大30fps)。2026-12-25確認。上流commit未固定、外部コードコピーなし。

## 提案契約
カメラ全体の tag/config gate を姿勢推定停止と同一視しない。共有camera serviceの寿命に属する単一producer/単一ownerのsubscriber admission guardを設ける。guardとendpoint登録情報はproducerが将来も参照できる安定した領域に保持する。producerはgateを経由せずendpoint pointerを先読みしない。短い同一ロックでopen確認と利用権取得を原子的に実施、ownerは同じロックでclose（新規利用権禁止）。利用権は姿勢推定向け画像/通知生成、queue API、notify APIからの復帰、最後のendpoint参照まで保持する。画像copy、driver、queue、notify、waitをロック内に入れない。例外/失敗時も必ず解放。close後も共通カメラ取得と他subscriberは継続する。
ownerは自身の直列stepで停止を公開、以後視覚結果を適用しない。publisher guardがclosedかつactiveなしを確認してから capture queue/pending を回収・廃棄する（IMU伝播は別契約）。118のworker ACK drain/終了許可と、IMU/reset等の全他通知元の退役、owner自身の最終アクセス、OS task/TCB寿命確認を独立に要求し、これらすべてが完了して初めてendpointを解放/再利用する。待機が永久化した場合は資源を隔離したまま障害報告し、強制freeしない。guard自体はproducerの停止確認なしに破棄しない。再登録はowner管理下で新epoch/endpointを割り当て、古いpointerを持ち越さない。単一producerを前提とし、複数publisherなら各利用権の参照数/独立barrierが必要。既存tag gateを置換しない。

## 有限状態探索
tests/clone_publisher_quiesce_model.js。3 shared camera frames、各frameのqueue失敗mask 0..7、notify成否の両遷移、owner close/drain/retire、producer begin/finish/publish/notify/epilogueを列挙。notify成功/失敗は同じモデル状態へ遷移するがedgeは区別。停止後はnoticeを破棄し、他アプリ向けframe数は有限terminalで全3を要求。各mask独立に重複状態を除く。worker/他通知元は既にquiescentと仮定した局所モデルであり、実RTOS/C++並行メモリ順序や実際の画像取得時間は模擬しない。全terminalに到達したという性質は有限遷移下でのもので、実スケジューラの公平性や永続障害に対するliveness保証ではない。

| 方式 | 状態 | 遷移 | 早すぎる退役edge | 退役後queue edge | 退役後notify edge | terminal |
|---|---:|---:|---:|---:|---:|---:|
| flightのみ | 696 | 1313 | 114 | 36 | 60 | 20 |
| 全epilogue guard | 582 | 1055 | 0 | 0 | 0 | 20 |

実行: GitHub保存用JS関数そのものをV8ホストで実行しassertion PASS。Node CLI、C++、実機、RTOS未実行。件数は合成状態/edge数であり発生確率ではない。反例: shared camera frame; pose enters → finish returns valid notice → owner closes pose admission → owner retires pose endpoint → queue overwrite。安全モデルでも他appの3frameを全terminalで維持したが、実FPSや処理時間は未測定。

## 資源・精度
候補: closed/activeの2bitを32bit状態に格納、ESP32-S3の短時間lockとendpoint pointerは別（ABI/sizeof未測定）。新規画像buffer 0B、追加FP演算0。30fpsでbegin/endの60 critical section/s、1区間1000cycle仮定なら240MHz×2全体の0.0125%（片core0.025%）。競合、割込、実queue、通知、他処理、停止pollを含まない。追加姿勢推定精度は未測定。停止時残りepilogue時間は測定対象、30fps周期33.3msから上限を保証しない。他appのcameraを停止する設計を避ける。

## 次
安定領域の固定容量C++ subscriber guardと実tag/queue/wakeの接続試験（close直前に取得した利用権、queue/notify失敗、再登録、実thread）。停止中visualをACK drainのみへ接続し、永続障害の隔離を設計。本番loop・遅延姿勢の高周期予測・長時間3D評価へ。既存firmware・基本方針・CI設定は今回変更しない。
