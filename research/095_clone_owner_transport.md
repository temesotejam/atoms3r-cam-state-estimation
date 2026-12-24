# 095: 固定容量owner transportと期限切れACK隔離
2026-12-24 JST。開始main ab4a598b275bedd7fdc8c9b71e6e3c78d06f62c6。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、093/094、clone_lifecycle/visual_commit/shared_patch_consumer、CIを確認。094 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51593810052 は23/23ジョブ成功（新owner-timing環境含む）。
## 問い
期限超過やepoch変更で融合側のcloneを無効化しても、旧workerがまだ単一参照bankを更新し得る。新ticketを直ちに送ると新旧bankが競合する。融合の有効性とworkerの占有権を分けられるか。原典: ESP-IDF v4.4 ESP32-S3 FreeRTOS https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html （静的queue、SMP）、ESP Timer https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html 、M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM 。上流commit未固定、外部コードコピーなし。
## 実装
include/clone_owner_transport.hpp は単一融合owner専用の状態機械（RTOS同期・queueそのものではない）。idle→pending→draining→idle。beginは正しいepoch、単調増加seq、正確な融合時刻stamp、実gyro bracket、壁年齢<=50ms（暫定）を要求。reset/expireでdraining、期限切れでも新ticket発行不可。ACKはepoch/seq/stamp一致かつworkerが全bankアクセスとleaseを終了したことを意味する。古い/重複ACKは拒否。owner受信時の壁時計で検査し、worker完了時刻は信用しない。タイマー未実行でもlate ACKはexpired。時計逆行は拒否。期限判定の引き算は未来時刻を拒否した上で行い、加算overflowを避ける。seqはepochをまたいで単調、再起動は全タスク停止後に再構築。
重要: これはtransport eligibilityのみで、完全なCloneTicket、bankSeq、cal/revision、論理時刻の期限、QR品質、Joseph採否は既存owner/lifecycleで別途検査。reset/expire/expired時に呼出側がcloneと論理bankを即無効化、ACK受信後の次のbank操作は必ずseed（旧bank破棄）。この連携は未実装。ACKが来ない場合は視覚停止のままIMUを継続し、強制解放しない。実queueは長さ1の静的request/responseを候補にし、上書き禁止。ACKを落とさない、enqueue失敗時のtransaction復旧、resetとseedの原子化、lease解放確認、クロスコア同期は次回。現ファームには未接続。
## ホスト実行
実g++ C++11 -O2 -Wall -Wextra -Werror および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie で両方PASS。1440合成条件=6開始遅延(0/5/10/20/30/50ms)×6処理遅延(0/2/8/20/40/60ms)×timer有無×reset有無×10時刻位相。timely 480、expired 120、drained 840。各条件で重複/古い/誤stamp ACK、bracket不足、論理時刻不一致、再発行、逆行時刻を検査。追加で50ms境界、連続reset、UINT64_MAX近傍を検査。timelyは姿勢補正成功ではない。実並行スケジュールやqueueではなく、直列イベントの合成試験。ホストblob SHA: header 74b64cb7c92ccd343fdb6e28f8c08112821c9a75、test e4f29b28a0da39777f24e5e60130b4c8b76fc789。CI追加。
## 資源・トレードオフ（仮定）
x86_64 sizeof 64B（7 uint64+1 enum+padding）、key24B。従来093の履歴+要求/応答632Bに単純加算で696B（queue control/stack/同期/実ABI別）。追加画像0B、動的確保0、浮動小数演算0。仮に200Hz期限poll+30Hz begin/complete各1回=260呼出/s、1呼出100cycleと仮定すると240MHz×2合計比0.00542%（実測ではなく、キュー/ロック/ログ/融合等除外）。遅いworkerがACKするまで新規観測を拒否するため、補正頻度は低下するがbankの競合を回避するための契約。精度未評価、実機sizeof/CPU/同期未測定。
## 次
静的queueと実owner transactionの接続、通知・gyro bracket到達時刻、遅延姿勢から現在時刻への予測、長時間雑音付き3D評価。既存ファーム・基本方針変更なし。新CI未確認。
