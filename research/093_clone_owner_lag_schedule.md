# 093: 画像workerと融合ownerの時刻契約・固定遅延の反例
2026-12-24 JST。開始main b506d4d1b7f81622b17b9c99bc758c2b2a140f0f。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、067/060/092、lifecycle、atomic propagation、visual commit、monitor、shared patch consumer、main/camera diagnostic、PlatformIOを確認。092 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51574130873 の全22ジョブ成功をAPIで確認。
## 問い・ソース監査
現在の画像worker出力をそのまま融合ownerへ接続できるか。src/main.cpp (blob 7c145d7859668429d49cc7153044ec521d49e93b) はAsyncTiltと履歴の診断で、clone共分散は未接続。src/camera_diagnostic.cpp (5dcd03854b31b9e16db4de50ff59adea36e15d20) はcore0のpatch taskで履歴補間、画像lease解放後QR演算。driver timestampは露光中点ではない。include/shared_patch_consumer.hpp (a811a7d4c827053c0b12a5bf3451cd1216096d59) は単一bankを追跡後に上書き、ObservationはrefStampを持つがrefSeqや線形化revisionを持たず、seed/観測不能では候補publishがない。CloneLifecycle::beginはstamp==timeを要求し、既に通過した撮影時刻へのcloneを拒否する。従ってQR結果到着後に現姿勢を複製するのは不可。
原典: OpenVINS https://docs.openvins.com/gs-calibration.html （時刻誤差・外部校正）、https://docs.openvins.com/propagation.html （慣性伝播）、Espressif https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （共通us時計）、M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core）。2026-12-24閲覧。上流コミット未固定、外部コードコピーなし。
## 提案（未実装）
撮影通知をQR結果と分離し、単一ownerへ先に送る。撮影時刻t、壁時計w、確定融合時刻s=w-L（固定遅延Lの候補）を分ける。実gyro bracketが利用可能ならtまで区間を分割伝播してcloneを作る。未来側sampleなし、epoch/cal不一致、既にs>t、pendingありならその画像は棄却し、workerにbankを上書きさせない。ownerだけがticketとD/Cを確定し、workerはimmutable ticketと同じ線形化で追跡・QRを行う。workerの完了にはcaptured/usable/bankSeqを必須にし、seed/失敗も通知する。所有権は1件、送受信は固定容量の値コピー、QRをロック内で行わない。workerが止まれば期限でclone無効化するが、workerが旧bankの操作を終了しackするまで新ticketを発行しない。遅延完了はepoch+seqで棄却。時間順・校正変更・リセットでbankとcloneを同時に無効化する。画像leaseを長く保持する可能性があるため既存共有プールの空き・capture dropを計測し、他clientを止めない。FIFO overflow/gyro gapは明示棄却しIMU基準へfallback。
重要: lifecycleの論理年齢s-tだけでは壁時計のw-tを保証できない。50ms壁期限を別に検査し、超過時はcaptured=false相当の無効化を候補とする。出力は遅延融合状態を確定時刻付きで保持し、別途最新gyroまで再伝播した予測のみを高周期公開（未実装）。遅延融合状態を現在時刻と偽らない。予測の共分散・bias修正・gyro coverageと公開の原子性は追加検証。
## 合成スケジュール
tests/clone_owner_lag_schedule.js。実行環境のV8 JSで実行、Node CLI・実C++未実行。200Hz gyro、sample到着0.5ms後、開始位相10種(0〜4.5ms)、撮影通知1/5/12/24ms、clone後worker2/8/20/40ms、L=0/5/10/20/30ms、画像10/約30Hz。各ケース120frame、1600スケジュール/方式、192000frame/方式（2方式384000イベント）。時刻は整数us、遅延は各ケース内一定。即時処理・競合なし・全画像品質良好と仮定。1件pendingは処理終了まで解放されない。参照間隔140msを超えたらseed。期限50msちょうどは許容。結果は融合候補であり補正採用や精度ではない。
|Hz|L ms|通知遅れ|bracket不足|busy|壁期限超過|seed|pair候補|論理期限だけでの期限超過pair|
|--:|--:|--:|--:|--:|--:|--:|--:|--:|
|10|0|19200|0|0|0|0|0|0|
|10|5|9600|0|0|0|80|9520|0|
|10|10|9600|0|0|0|80|9520|0|
|10|20|4800|0|0|3600|90|10710|3570|
|10|30|0|0|0|4800|120|14280|4760|
|30|0|19200|0|0|0|0|0|0|
|30|5|9600|952|1078|0|80|7490|0|
|30|10|9600|0|1200|0|80|8320|0|
|30|20|4800|0|1800|1800|90|10710|1770|
|30|30|0|0|2400|2400|120|14280|2360|
各行19200frame。壁期限方式は全条件で期限超過seed/pair=0、保存則と両方式で同じ通知/bracket/busy数をassert。L=20ms・worker40msは論理年齢40msでも実年齢60ms、L=30msでは70msとなる。10Hz・L30msで論理期限だけなら期限超過pair4760件。固定遅延は通知棄却を減らす一方、画像計算の残り期限を50-L msに縮める。30HzではL5msのgyro bracket不足952件も発生。全条件等重みは実機分布ではなく、L30msの選定根拠ではない。実機の通知/worker/gyro分布を先に測る。
## 資源（理論・仮定）
200Hz、L<=30msと5ms bracket用のgyro記録は少なくとも約8件、余裕込み16件候補。1記録 uint64 stamp+3 float=20B（8B整列で24B）、16件384B。既存CloneVisualSnapshotはticket56B+D/C72B=128B論理サイズ、結果ticket56B+QR48B+bankSeq8B+rank/flags約8B=120B候補。1要求1応答なら主要値領域632B、キュー制御/通知記録/同期/予測共分散/lease等別。追加画像コピー不要案だが既存slot保持による余力減少は別途測定。30Hzで128+120Bの値コピーを片道各1回とすると7440B/s、2回なら14880B/s。仮に転送+比較2000cycle/画像なら30Hzで240MHz×2比0.0125%（同期、伝播、再予測、QR、ログ除外）。遅延予測を毎回全再計算すると100Hz出力・L30ms・200Hzで最大概算6区間/出力、600区間/s追加（通常200Hz伝播の3倍）。逐次予測と補正時のみ再伝播を比較すべき。精度・CPU・RAM・期限は実機未測定。
## 次
実画像のdriver timestamp→受信→通知、gyro bracket、worker時間、lease占有を共通時計で記録できる比較envを先に追加する。次に固定容量の二段ticket/完了ack、確定時刻と壁期限の分離をC++で実装・回帰し、長時間雑音付き3D NEES/NISを進める。現ファーム・CI・基本方針は不変。ローカルGitのDNS解決失敗を確認、GitHub連携で保存する。
