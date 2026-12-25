# 110: 通知駆動のlost-wakeup反例と有界待機
2026-12-25 JST。開始main 01ab8f424b43fc841ee8c740e0596c79c0d377f5。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、109、capture pending/dispatch/queue、owner mailbox/queue、platformio.iniを確認。109 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51723549881 。052の1kHz制御通知モデルとは別に、capture/ACKの複数producerと単一fusion ownerの通知競合を対象にする。

## 問い・原典
キューの空確認とsleepの間に通知が到着しても、データを取り残さず、無駄なworkerポーリングを抑えられるか。
- ESP-IDF v4.4 ESP32-S3 FreeRTOS API https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html : xTaskNotify/eSetBitsはOR、通知はpendingを保持、xTaskNotifyWaitは既にpendingの通知も受ける。index 0を他用途と共用しない。上流commit未固定、外部コードコピーなし。
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz×2、GC0308最大30fps。2026-12-25確認。

## 提案（未実装）
通知はデータそのものではなく再検査のヒント。capture/ACK/IMU/resetの各bitは合流可能、カウントとして使わない。producerは必ずqueue/historyの公開成功後に通知する。ownerはACK・reset・IMU・captureの実データを処理し、待機前に通知状態を手動clearしない。xTaskNotifyWait(0, UINT32_MAX, &bits, boundedTicks) の終了後、通知bitに依存せず全入力を再検査する。queue/historyの同期がデータ可視性を保証する契約。失敗したACK送信は102の同一値再送を維持し、capture overwriteやIMU欠落は既存契約に従う。通知をキューに代用しない。
workerは要求通知で起床、ACK再送待ちには有限timeoutを持つ。ownerは200HzのIMU期限・保留画像のhorizon・ACK期限を維持し、通知なしでも次の期限に起床する。処理回数を有界にし、連続通知でもIMUと他タスクを飢餓にしない。壁時計を毎回再確認し、tick丸め・スケジューラ遅延を期限保証と混同しない。1ms未満の期限はtick待ちだけで保証できない。107のhorizon snapshotと109のreset直列化は変更しない。起動時はtask handle/queue初期化後にproducerを起動する。実RTOSタスク未接続。

## 合成検証
tests/clone_event_wake_model.js をJS実行環境で実行（node互換の純JS関数、Node CLI自体は未実行）。独立captureとACK各1件、各producer内の2操作とownerのcheck/wait/serviceの順序を保つ全並べ替え。通知受理/clearは原子的に抽象化。service markerがblocked中なら実行しない、後でreadyになる場合は再検査機会ありとする。最後にqueue非空でpendingもreadyもなければlostと判定。これは有限抽象モデルであり全RTOS interleaveの証明ではない。

| 方式 | 並べ替え | 通知喪失 | 空service |
|---|---:|---:|---:|
| 公開後通知・手動clearなし | 210 | 0 | 50 |
| 公開後通知・check後に手動clear | 420 | 14 | 44 |
| 通知後に公開・手動clearなし | 210 | 48 | 60 |

反例（clear）: p1 s1 check p2 s2 clear wait service。反例（先通知）: s1 p1 s2 check wait service p2。数値は合成順列数で確率・実機頻度ではない。空serviceは許容し、データ未到着を成功とみなさない。実際のtask state clearはモデル上のbits/pending同時消去に対応する。通知値だけclearするAPIと区別する。

## 資源と期限（仮定）
worker 1ms間隔ポーリングは1000検査/秒、画像30Hzかつ要求1件/画像・再送なし・別の起床なしなら通知駆動の要求起床は30回/秒（970回削減、97%）。1検査または起床処理を同じ1000cyclesと仮定した比較では970000cycles/s=デュアルコア全体0.2021%、片core0.4042%相当の差。実際の起床・通知・context switchコストは異なり、この値は実測・削減保証ではない。ownerはIMU 200Hzの仕事を元々必要とするため同じ削減率を適用しない。1ms周期の整数us位相0..999ならpoll待ち0..999us、平均499.5us（等分布仮定）；通知方式は固定poll位相待ちを除けるが実起床遅延は未測定。通知bit 32bitはRTOS既存TCB領域、追加payload/画像0B、handle管理・stack・RTOSメモリ増分は未測定。浮動小数演算なし。姿勢精度は直接評価していない。基本方針・既存firmware設定変更なし。

## 次
実owner reset/dispatchとgate接続、通知adapterのtarget smoke、実RTOSタスクのwake/timeout試験、取得timeout/flush境界、遅延姿勢の高周期予測、長時間雑音付き3D NEES/NIS。
