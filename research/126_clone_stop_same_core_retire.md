# 126: 同一core協調停止・OS退役証明の実FreeRTOS診断

2026-12-26 JST。開始main 05e1b6ee0cc23dca16d1b1f333b7d70d70b9d120。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、125、実stop adapter/transaction/mailbox/pump/guard、owner_queue_smoke、platformio.iniを確認。125 CI 24/24 success（host回帰と対象ビルド、実機ではない）: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51842340808

## 問いと根拠
workerのrelease/acquire quiescenceはタスク削除やTCB解放の証明ではない。IDF v4.4.7 tasks.c のvTaskDeleteは自task、他core上で実行中、他core固定の場合にidle cleanupへ送る。いずれでもない場合xFreeNowとなり呼出内でTLS cleanupとprvDeleteTCBを行う。この差を利用し、診断に限りownerとworkerをcore1固定、worker自発suspend、resume元なし、ownerがeSuspendedを確認してから同一coreで削除する。eSuspendedの一般的なsnapshot、別core削除、自己削除要求、timeout、TLS callback開始はいずれも単独では再利用証明にしない。TLS callbackはTCB解放前なので今回は使わない。Arduinoバイナリが上流と完全一致することは未検証、IDF 4.4.7 macroおよび必要config以外では診断を拒否する。静的stack/TCBはPASSでも再利用せず、削除後handleを読まない。

## 実装
既存owner-queue-smokeに独立した同一core診断を追加。既存cross-core publisher試験は変更せず先に実行する。実transaction、静的FreeRTOS mailbox、worker pump、spinlock guard、task notification、統合stop adapterを接続。synthetic seed dispatch→publisher admission内でstop→guard閉鎖→別task workerがACK publish/notify→owner drain/permit→worker quiescence/suspend→owner最終アクセス終了→同一core vTaskDelete→OS証明→endpoint detachの順を確認する。視覚採用rev=0、n=6、合成clockのadvanceも検査。外部通知元は作っていない（ISR/実camera driver/他app/実IMUなし）。失敗は静的資源とowner通知先を保持し再利用しない。timeoutは実esp_timer 2s、推定時刻は合成値。新規診断のビルド・実行は未確認、既存CIのowner-queue-smoke envでビルド予定。

## 定量評価
追加画像buffer 0B、動的割当を診断コードから明示的には行わない。追加診断task 1、stack 4096B、TCB 1、独立transaction/queue、scratch、covariance、guard等の固定fixture。総RAMはABI/SDK依存、起動ログで各sizeofを出す。既存本番envに影響なし。停止時pollは1tick間隔、理想的にtick 1kHzなら最大約2000回/2s（実スケジュールで変化）。1回1000cycles仮定では240MHz×2の全体0.2083%、OS/通知/queue/実worker演算を除く。通常の姿勢推定には追加pollなし。実CPU負荷、停止遅延、姿勢精度は未測定。

## 一次資料
- https://github.com/espressif/esp-idf/blob/v4.4.7/components/freertos/tasks.c （取得blob 455495288e82d390447c297a54bb358c29fe645f、vTaskDeleteの分岐）
- https://github.com/platformio/platform-espressif32/blob/v6.7.0/platform.json （取得blob e425a7defc083f60af3efb5850b3878de587c968、Arduino package ~3.20016.0）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.4/esp32/api-guides/freertos-smp.html
- https://docs.espressif.com/projects/esp-idf/en/v4.4.4/esp32/api-reference/system/freertos_additions.html
- https://docs.m5stack.com/en/core/AtomS3R-CAM

## 次
126 CI確認とSDK/config適合の確認。実外部通知元・異core workerの退役証明は別途設計する。今後は本番owner/worker loopへの接続、現在時刻への高周期姿勢予測と長時間3D評価を優先。基本方針・本番firmware変更なし。実機未接続。
