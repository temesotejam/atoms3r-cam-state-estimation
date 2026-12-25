# 125: 固定容量C++統合停止adapter
2026-12-26 JST。開始main be77f2ff1b945e355ea478b8bf3a2e69980626e0。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、124、guard/drain/transaction/mailbox/transport/pump実headerを確認。124 CI 24/24 success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51834835323 （ビルドとhost回帰、実機ではない）。

## 問い・実装
既存部品を同一owner lifetimeに束ね、timeoutだけでdetachできないAPIにする。CloneStopIntegrationは固定されたguard/transaction参照、既存CloneStopDrain、owner-only uint8_t bitmaskを保持。ownerBeginがclose→stopVisual→worker stop requestを直列化。ownerPollは実transactionに転送、fault/unmatchedをsticky化（unmatchedも保守的に隔離する新規選択、運用上の誤隔離は未評価）。retry_clockはfaultではない。既存worker pumpの境界でquiescentを公開する。独立の外部通知元の閉鎖・最終アクセス、publisherのquiet、workerのquiescent、ownerの最終pipelineアクセス、OS退役証明を順に確認。ownerDetachはendpointを返すだけで破棄しない。IMU loop/共有cameraは対象外。timeoutは診断のみ、後から正常退役できる。faultは再利用を禁止、正常なACK待ちと区別。fault後のpollは停止し、完全停止・復旧の別手順が必要。
前提: ownerは単一で直列化し全dispatch/poll/faultを経由、guardのattach/detachを外部から勝手に行わない。通知元/OS証明は信頼される呼出側契約であり、このクラスが実際のOS寿命を検査するわけではない。workerDrainの利用はworker境界のみ、quiescent公開後はアクセス不可。guardとcoordinatorは全呼出元より長寿命。queue/RTOSの強制reset/deleteなし。

## 検証
既存実headerを使うC++11 host回帰をCIに追加。実transactionのseed dispatch、実mailbox/pumpと単一slot模擬queue、実guardのcallback内で停止、ACK公開epilogue内でownerがpoll/permitする逐次interleave、clock regression、有限ACK失敗0..4、peek後receive失敗、late sticky fault、独立退役条件、timeout後の正常解放、100回の永久障害を模したprefixを検査するコード。ループ条件の組合せは in-flight 80件、idle 12件、合計92件; 実行結果はCI待ち。実スレッド/RTOSを模しているわけではない。ローカルgitはDNS解決失敗で取得できず、既存header一式のローカルC++実行は未実施。
再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/clone_stop_integration_host.cpp -o /tmp/clone_stop_integration_host && /tmp/clone_stop_integration_host

## 定量評価（設計値）
既存drainを置換使用すると追加は参照2本＋uint8_t 1個＋alignment。32bit ABI・4B alignment仮定で総sizeof 16B、drain単体4Bに対し+12B。64bit ABI・8B alignment仮定で総24B（実測なし）。画像buffer・追加task・動的確保・浮動小数点演算0。200Hzの停止確認×仮定1000 cyclesで全2core/240MHz 0.0417%（片core 0.0833%）、実際のlock/queue/OS費用を除く。姿勢精度への直接的演算変更なし、実測精度・周期・余力は未評価。永久障害で有限停止時間は保証しない。

## 一次資料
- ESP-IDF SMP task deletion: https://docs.espressif.com/projects/esp-idf/en/v5.0.1/esp32s3/api-guides/freertos-smp.html （他core実行中taskの削除回避、idle taskによる解放。対象SDK実ソースの退役証明は別途必要）
- 対象固定SDK系列資料: https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html
- M5Stack: https://docs.m5stack.com/en/core/AtomS3R-CAM
上流commit未固定、外部コードコピーなし。

## 次
新CI結果確認、外部通知元とOS退役証明の実RTOS診断、実owner/worker loop統合、高周期現在姿勢予測・長時間3D評価。本番firmware、基本方針は変更しない。実機未接続。
