# 118: 固定容量協調停止のrelease/acquire handshake
2026-12-25 JST。開始main 75192fec16948f8d922c26b2e790cf26c6953d01。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、117、mailbox/transport/pump/timed worker、platformio、CIを確認。117 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51783595934 。実機未接続。

## 問いと実装
停止フラグを複数持つ代わりに、単一の32bit enum atomicで running -> draining -> permitted -> quiescent を表現する。ownerだけが最初の2遷移、workerだけが最後の遷移を実施するため、契約内ではCAS不要。release store/acquire loadを使用。ownerは同一serialized stepで全dispatchをgateし、一致ACKの回収でmailbox idleになった後にpermitを公開する。workerはsend/notify epilogue終了後のstep境界でpendingなしを確認し、全共有資源の最後のアクセス後にquiescentを公開する。通知はhintのみ。停止中のvisual棄却、tag gate/publisherの停止、実task join、TCB/queueの寿命、永続障害は別途実装。quiescentはメモリの引渡しであってOSのtask終了ではない。新しいinstanceでのみ再起動し、live resetしない。既存本番loopにはまだ接続しない。

一次資料: ESP-IDF v4.4.8 ESP32-S3 FreeRTOS https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32s3/api-reference/system/freertos.html （task deletion、static/dynamic taskの寿命）。C++ memory order https://en.cppreference.com/w/cpp/atomic/memory_order 。C++11 atomic enumを使用し外部コードのコピーなし。対象Xtensaのlock-free性/生成命令は未確認。ESP-IDFの実task APIにこのホスト試験を適用したとは主張しない。

## ホスト検証
ローカルgitはDNS失敗。GitHub connectorの実headerを手動転記し git hash-object で原文と一致確認: mailbox 54b18c12be3a8b7c2ebe890994fa6fc121c0ca71、transport 74b64cb7c92ccd343fdb6e28f8c08112821c9a75、pump e0934aa0bfdc674e955032794c5f5f8b218dc661。g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/clone_stop_drain_host.cpp と -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer の実行は両方PASS。
```
PASS mailbox_cases=202 attempts=10302 threaded=1000 sizeof=4
```
実mailbox/pumpと逐次fake queueでACK失敗0..100回×停止時期2条件。ACK送信成功callback内でowner clock逆行を注入（ACK保持）、正しい時計で回収し、workerのepilogueが残る間は終了許可が立ってもpendingにより終了できないことを検査。画像処理callbackは1回、ACKの再送のみ。別試験1000回は実std::threadでrelease/acquireによる両方向の非atomic payload可視性を検査し、最後にjoin。RTOS queue/通知/leaseを模擬した逐次試験であり、実カメラや実FreeRTOSでの並行検証ではない。TSan未実行。期限切れ/不一致/永続故障の統合、tag gate・full ticket・visual棄却・全dispatch pathへの接続は未実施。

## 資源・精度・次の課題
PC sizeof(CloneStopDrain)=4 B、画像バッファ0 B、動的確保・浮動小数演算なし（adapterのみ）。ESP32-S3 ABI、atomicコスト、追加stackは未測定。1回1000 cycles、290回/sと仮定した単純試算は240MHz×2に対し0.0604%（OS、競合、追加通知を除く。実測なし）。姿勢の計算アルゴリズム変更なし、精度未測定。CI host回帰追加。次はtag gate/publisher quiesce、停止時visual棄却を実ownerに接続、永続障害の隔離、実loop統合、遅延姿勢から高周期予測。基本方針・既存firmware設定を維持する。
