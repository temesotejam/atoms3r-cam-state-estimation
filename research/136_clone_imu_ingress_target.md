# 136: 独立IMU取得の実FreeRTOS周期診断と共通開始tickの修正

2026-12-26 JST。開始main eeb995f7c90547ae18549ccdb3a8c761940499df。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、135、入口/履歴/replay/周期/既存targetを確認。135 CI run 51908093379 は24/24 success（host含む）。基本方針、本番、履歴16件は変更しない。

## 問いと実装
実FreeRTOS APIを用いて独立した合成gyro producer (core0) とowner (core1) を接続し、200/400Hz取得→200Hz replay、12/60msのowner停止、500ms境界でepoch切替を診断できるか。
- 1秒ずつ2条件。400Hzは1ms tickの2/3 tick交互（平均2.5ms、理想時刻に対して最大0.5ms量子化差）。実行時刻はesp_timerで取得し、実行できなかった取得枠を後から捏造しない。連番はスケジュール枠に対応し、満杯・skipの欠落を後続の受理標本から検出。実センサのODR/DRDY/FIFOの時刻ではない。
- 16件固定FIFO、8件/owner wakeまでdrain（epoch拒否も予算に含む）。epochは固定スケジュールで独立切替し、境界レースによる旧/先行epoch拒否を集計する。本番のreset handshakeではない。
- 15ms遅延の合成真値anchor、一定z軸回転1rad/s、gyro1.2rad/s、既知bias0.2rad/s、maxGap7ms、maxAge10msで既存replayを利用。gap/履歴不足/鮮度/その他を別集計。validのq成分L1誤差<1e-4を診断条件にする（実測精度でない）。この診断は真値anchorで復帰できるので実融合器の欠落後回復を証明しない。snapshot読取の実2core診断は133に残し、本回のreplay結果は集計のみ。
- send/drain elapsed最大（OS/競合込み）、受理/満杯/欠落/拒否/予算到達、期限skip、鮮度をログ。実機で初めて取得する値。full/gapの発生回数や正確な周期を無条件PASS条件にしない。終了semaphore後にproducer統計を読み、残り最大16件を2回の有界drainで回収。静的資源は再利用しない。

## 既存診断の開始tick
133のperiodic reader/ownerは未来の共通baseをそのままxTaskDelayUntilのpreviousにしていた。公式APIはpreviousを現在時刻から初期化する契約であり、未来時刻を入れるとtick wrap判定を誤るリスクがある。新旧診断とも現在tickから共通baseまで待つhelperを追加し、その後は絶対周期を使用する。100tick以内の未来のみ待機し、遅着時は追いつき処理を行わない。固定100tick前提の診断専用。IDF実コード全文の確認は今回はできず、実機での修正効果は未確認。

## 合成検証
tests/clone_imu_ingress_tick_model.js をJS実行環境で評価、逆算2202条件（独立探索oracle）、開始/32bit wrap 1206条件、skip収支202条件すべてPASS（計3610条件）。tick整数算術のみ、実FreeRTOSの実行ではない。新規targetのコンパイル/実行は未確認。本回モデルは手動実行でCI未追加。

## 定量設計
| 項目 | 200Hz | 400Hz |
|---|---:|---:|
| 1秒の取得枠 | 200 | 400 |
| owner replay枠 | 200 | 200 |
| 12ms停止中の理想到着数 (位相依存) | 2〜3 | 4〜5 |
| 60ms停止中の理想到着数 | 12 | 24 |
| 16件queueの空からの周期換算 | 80ms | 40ms |
| 8件drain×200Hzの理想上限 | 1600件/s | 1600件/s |
| queue send/receive各1000cycles仮定の2core負荷 | 0.0833% | 0.1667% |

停止前のbacklog、同時境界、tick jitter、復帰時刻次第で変動。400Hzで60ms停止・空queueを仮定すると8件程度が満杯棄却の候補（実測なし）。定常時の理想受信余裕は400Hzで6件/owner周期。8件drainのqueue操作のみ33.3us/240MHz片core仮定。15ms replayは平均400Hzで約6区間、各1000cycles・200Hzなら2core合計0.25%（追加の理論概算、実機計測でない）。OS/センサ通信/競合/本番融合/画像処理を除外。
2診断caseの静的stack計8192B、標本保存計1280B、計9472B＋TCB/lock/indices/semaphore/統計/整列等。2caseは順番に実行し同時producerは1個のみ、既存owner stackを利用。target ABIとstack余裕は未計測。追加画像buffer0B。本番負荷増加なし。

## 一次資料
- ESP-IDF v4.4 FreeRTOS API、xTaskDelayUntil と vTaskDelay: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/api-reference/system/freertos.html
- ESP-IDF v4.4.7 task source (参照候補、今回はweb取得不可): https://github.com/espressif/esp-idf/blob/v4.4.7/components/freertos/tasks.c
- 入口実装: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/eeb995f7c90547ae18549ccdb3a8c761940499df/include/clone_imu_ingress.hpp
- 135 CI: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51908093379

次: 新CI確認。実機でowner-queue-smokeの200/400Hzログ、開始tick、full/gap、stack余裕を確認。実センサ未接続中は長時間雑音付き3D融合対IMU単独のホスト評価を優先し、診断を本番と混同しない。実機負荷・実姿勢精度・本番統合未検証。
