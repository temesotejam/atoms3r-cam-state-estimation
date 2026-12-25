# 109: 撮影タグの短時間ロックと校正変更のquiesce
2026-12-25 JST。開始main bc62582025d582f198477d627214020ffca35731。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、108、pending/queue/locked pool、owner smoke/CIを確認。108 CI全24 job success (https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51715422298)。

## 問い・一次資料
校正変更要求時に新規取得を止め、進行中の取得が終了してから設定変更・flush・owner resetを実行できるか。ESP-IDF v4.4.5 ESP32-S3 SMP https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html : portMUX_TYPE による両core排他、短いcritical section、内部でRTOS API/待機をしない。M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz×2、camera最大30fps)。2026-12-25確認。上流commit未固定、外部コードコピーなし。

## 契約
単一設定owner・単一producer、全利用者の設定変更は同一gate経由。起動時closed、requestChangeで即時新規取得を停止する（flight中でも可）。flight終了まで設定変更を開始しない。flight中にcloseされた画像の通知は棄却。driver frame返却・publishCopy終了後にfinish/abortを必ず呼ぶ。設定ownerはreadyを確認後、driver設定・flush・fusion resetをロック外で完了してactivateする。epoch/calの辞書順とsinceUsの厳密増加を強制、異常時closed維持。snapshotはclosed中epoch=0。epochの巻き戻りやABA禁止、clock resetはgateの停止・再初期化契約が別途必要。カメラ取得のtimeout/強制中断は未実装。flightが終了しない場合は進行不能であり外部watchdogが必要。
短時間lockは値と2フラグのみ。driver/queue/waitをlock内から呼ばない。finishとqueue送信の間にreset可能なため旧通知は残り得る。ownerは自らのreset/dispatchとtag変更を直列化し、既存pendingのepoch/cal検査で棄却すること。既に走行中のworker ACK隔離は既存transportの契約を維持。露光時刻境界は未校正。実driver flush/owner loop未接続。

## 検証
g++ 14.2 C++11 -O2 -Wall -Wextra -Werror -pthread および ASan/UBSan (-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie) PASS。既存pendingの型とmakeCloneCaptureNoticeを原文と同一の最小ヘッダにして、4000境界条件（2^54超の整数時計）と20000回の設定切替をproducer threadと並行実行。host std::mutex版 sizeof 72B。スケジューリング依存の試験で全interleave証明やTSanではない。試験した新規header blob 4774b9acefa65101694018fcd26e46683a3f374c、test blob 241c81370092ee33918d4aa75f0d837c8053e7c4。実ヘッダ使用のCIと既存owner-queue-smokeに静的capture queue/tag gateの逐次target smokeを追加。target build・実行は未確認。実機・露光同期・姿勢精度未検証。

## 資源（設計・仮定）
追加主要値24B tag+2 bool（padding/lock別、host総72B）、追加画像0B、動的確保なし（target gate）、追加浮動小数演算0。通常30Hz×2 lock区間（begin/finish）=60区間/秒、owner snapshot 200Hzを仮定すると260区間/秒。仮に1区間1000cyclesなら240MHz×2全体0.0542%、片core換算0.1083%。spin待ち/割込遅延/driver停止時間はこの試算に含まない。例えばflight残時間20ms+flush40msなら設定停止60ms、30fpsの約1.8周期。これは仮定で上限保証ではない。gateは精度を直接改善するものではなく誤tagによる観測混入を防ぐ。既存本体設定と基本方針は変更なし。

## 次
target CI、実owner reset/dispatchとgate統合、取得timeout・flush境界の実測、通知駆動とlost-wakeup対策、遅延状態から現在への高周期予測。
