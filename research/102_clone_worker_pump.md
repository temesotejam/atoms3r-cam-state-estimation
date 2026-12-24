# 102: exact workerのACK再送を一回処理に固定する
2026-12-25 JST。開始main 7ac2391553f47ae1531d5451de9ba8d1acca89c3。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、093/101、exact worker/owner transaction/mailbox/static queue/transport/pool、既存host testとCIを確認。101 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51659347406 の全24ジョブ成功をAPIで確認。
## 問いと原典
exact workerは画像leaseを解放してからQRとACK値を返すが、ACK送信に失敗した場合にcallerがprocessを再実行するとbankを二重更新する。単一worker側にACKを保持し、ownerの期限切れやepoch変更後も終了通知を失わないか。
FreeRTOS公式API https://learn.freertos.org/Documentation/02-Kernel/04-API-references/06-Queues/03-xQueueSend 、公式ソース https://github.com/FreeRTOS/FreeRTOS-Kernel/blob/main/include/queue.h （0 tickの送信は満杯なら即時失敗、値コピー）、公式対象仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM を2026-12-25確認。上流SHA未固定。外部コードコピーなし。
## 実装
include/clone_worker_pump.hpp は固定容量の単一worker endpoint。1 stepで受信1回、process最大1回、返信最大1回。送信失敗時は同じReply値を保持し、次回以降は送信だけを試す。再送成功したstepで次要求は処理しない。処理callbackはlease/銀行操作終了後にreturnする契約。永続障害や不正キーでは停止したまま（ownerのdrainingは安全側で維持）、監視・復旧は別設計。ポンプをtask稼働中にreset/破棄しない。callerは待機・通知などでwakeを制御し、busy loopを作らないこと。RTOS taskそのものやproducer/gyro接続はまだ未実装。
## 検証
tests/clone_worker_pump_host.cpp は失敗0〜100回×連続要求1〜8件、808条件、3636処理、181800再送。全条件で処理回数が要求数と一致、再送時receiveなし、最終payload一致。g++ 14.2 C++11 -O2 -Wall -Wextra -Werror とASan/UBSanの双方でPASS。ローカルgit cloneはDNSエラーのため新規2ファイルのみ同一内容を手動配置してコンパイル、git hash-objectとGitHubのblob一致確認（header e0934aa0bfdc674e955032794c5f5f8b218dc661、test 653d1970ccede3e15b26a25476afbf923fdeae5c）。fake mailboxの単体試験で実RTOSではない。既存tests/clone_exact_worker_host.cpp に実CloneOwnerMailboxと実CloneExactWorkerをFakeQueue経由で接続した追加回帰を実装。期限超過後のdrain、失敗5回以上、再seed、pair rank3とlease解放を確認する設計。こちらの新規C++は未実行。CIへ単体試験追加（コード最終commit ee56a69afb41211dad3f3db9c23d25d703cbfaa5）。
## 資源・期限（理論）
CloneOwnerReply 120B想定、boolと8B alignment込みpump 128B候補、request 128B一時領域（ABI/stack未測定）。小型fixtureのPC sizeof=24Bは実測だが実型とは異なる。追加画像0B、動的確保なし、追加FP演算なし。ACK再送で画像処理/QRを繰返さない。仮に再送wake周期1ms、初回送信からN回失敗なら追加遅延N ms（一定周期、スケジューラ遅延なしのモデル）。撮影から最初のACK送信まで38msなら残り12ms、12回失敗後の再送成功は50ms境界、13回では期限超過（ownerの受信待ちを含めない楽観モデル）。1ms wakeで空確認1000回/秒、1回200cycle仮定なら2×240MHz比0.0417%（同期/OS/実処理除外）。通知駆動の方が空pollを減らせる可能性があるがタスク周期・通知の取りこぼし・worst caseを要評価。実機CPU、RAM、精度、スケジュール未測定。
## 次
新CI確認。producer通知とgyro bracketを用いた時刻一致dispatch、worker task wakeとACK retryを独立比較envに接続する。遅延融合状態から現在姿勢への予測、長時間雑音付き3D NEES/NISを継続。基本方針・既存ファーム設定は変更なし。
