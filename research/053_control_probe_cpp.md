# 053: 固定10秒・1kHz模擬制御probeのC++実装
2026-12-23 JST。開始main 681a914228871dfb99b376ea90b16f4043262641。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、052、関連main/CPU probe/CI設定確認。既存envと推定アルゴリズムは維持。

## 問いと原典
相対時間のtimer APIで起動時刻が不明でも、期限を過大評価せずに1kHzの追加仕事を測れるか。ESP-IDF v4.4.7の esp_timer.c（blob 13c0adcb661f17994e69aa872a96f449329b5a03）をGitHub経由で取得。start_periodicは最小周期を適用し、内部でesp_timer_get_time()+period_usをalarmとして計算してからリストロックを取る。従って外部で読んだ時刻と厳密には一致しない。今回の測定はtimer実際のalarmを復元せず、start直前+1000usを明示的な論理release gridに設定。開始の遅れも期限予算に含める。内部alarmとの差は実機で直接計測していない。start前後の時刻差をログ化。新SDKの絶対時刻APIは既存固定版に持ち込まない。
- https://github.com/espressif/esp-idf/blob/v4.4.7/components/esp_timer/src/esp_timer.c
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html
- https://docs.m5stack.com/en/core/AtomS3R-CAM
上流tagのソースは確認したが、Arduino同梱バイナリとの完全一致は未確認。

## 実装
ControlProbeWindow: 一所有者・固定1000us・10000予定slot。通知数は起床ヒントのみ。最新slotのみclaim、重複拒否、欠落計数、全chunk完了かつfinish<=deadlineだけ成功。試験終了時の末尾未claimもskip。20ms通知待ちtimeoutは仕事を起動しない。4×256 iterationの既存整数kernel、core1 priority1（052のpriority2案より保守的）、stack 4096B。8回連続通知処理で1tick強制blockし干渉を抑える試験条件。timer callbackでは通知のみ、skip_unhandled_events=true。終了時timer停止結果を記録、競合callbackから解放済みhandleへの通知を防ぐためtaskとtimerを再起動まで保持（停止失敗なら測定無効）。再実行にはreboot。起動失敗もinvalid。永久starvationでは最終ログが出ないので外部ログ監視で無効とする。電源投入直後の10秒を測るためカメラ初期化・IMU静止校正・モード切替の影響が含まれ得る。定常状態の測定は別途必要。モータ出力、画像追加、融合変更なし。

## ホスト検証（実行済み）
g++ -std=c++11 -O2 -Wall -Wextra -Werror、ASan/UBSan付きも実行。境界、末尾skip、部分完了、重複、全未実行、1000位相×1000slot=100万合成周期をPASS。100usの仮定仕事ではphase<=900usで全成功、901..999usで全miss。sizeof(ControlProbeWindow)=48B（ホストのみ）。試験はRTOS実行/通知/CPU計測ではない。completeはclaim後に一度だけ呼ぶ契約、64bit時計の通常稼働範囲を仮定。
ホストファイルのgit blob: header e7a137160afc6108c579eb9da85ec6bd7401e94f、test 17384667eb4a8c006d2e90e2d8c7c0e02748a83d。

## 資源・評価
240MHz、1024 iteration/job、8–20 cycles/iteration仮定: 34.13–85.33us、片core3.41–8.53%、全体1.71–4.27%。通知等を2000–6000 cycles/jobと仮定すると全体2.12–5.52%。1000Hz予定枠、10秒で最大10,240,000 iteration、4096B stack予約、TCB/timer等は別、追加画像0B。CPU実測値ではない。最終ログのslots=ontime+miss+skip、stop==0、通知数、coalesced、forced_yield、late_max、response_max、stack_hwmを確認。強制blockの影響も含む。10秒の最終集計のみで時系列分布/p99は未取得。姿勢精度の変化は未測定。
比較env imu-control-probe / imu-camera-y8-robust-map-control-probe、既存100Hz probeと同時に有効化しない。CIにhost試験と2ビルドを追加。ローカルGitはDNS失敗、GitHub connectorで書き込み。ESP32 CI/実機/実CPU余力/タイマ開始位相の実測は未確認。

## 次
新CI確認。定常状態での手動開始・同一時間窓のIMU gap/画像FPS/log dropと結合、priority1/2を比較。共有client1の有界画像処理負荷、融合時の事前二重利用回避。基本方針を変更しない。
