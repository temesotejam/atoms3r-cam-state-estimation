# 287 高周期IMU入力によるrevision競合と直列処理の遅延
2027-01-02 JST / V8合成位相掃引 / 採用保留

## 問い
main ad0cbb8573ecbb2965b3c01b28860e83d8922091 の基本方針4ファイル、研究索引、#286、boot_replay_owner.hpp、boot_timed_mailbox.hpp を確認。#286の候補が入力ごとにrevisionを変えるなら、prepareからcommitまでに入力が来るだけで失敗する。単一ownerで処理を直列化すればこの競合は避けられるが、入力待ちと他処理の遅延が増える。C++統合の前に両方式の制約を評価する。

## モデル・再現
node tests/boot_revision_phase_sweep.js
ジャイロ200/400/1000Hz、加速度400Hzを仮定。独立した周期位相を50us刻みで全列挙（初回到着は50us～周期、独立等重みであり実機位相分布ではない）。prepareから公開完了までの合成占有時間D=100～5000us、(0,D]のイベントを数える。deadline、取消、gap、他の更新、履歴の利用可能性は正常と仮定。optimisticは新入力ゼロのみ許可する保守的代理（commit直前で判定する実装より厳しい場合あり）。serialはownerのみ処理を保留、センサ取得側は継続でき、開始時にキューは空、完了直後から処理可能と仮定。serialQnはn個のイベント容量に収まる率、serial250は容量4かつ最古の待ち時間<=250us。drain時間・既存backlog・jitter・実スケジューリングは除外。イベントはgyro/accel個別計数、同時刻も2件。serialの合格率は実際の初期化成功率ではない。
独立計数式と逐次列挙を比較、optimisticは独立一様位相の積 max(0,1-D/Tg)*max(0,1-D/Ta) と比較。

## 結果（実行した合成モデル）
68000条件、136024検査PASS。
|gyro Hz|D us|optimistic %|serial Q2 %|serial Q4+250us %|max queue|grid max wait us|
|---:|---:|---:|---:|---:|---:|---:|
|200|100|94.1|100.0|100.0|2|50|
|200|250|85.5|100.0|100.0|2|200|
|200|500|72.0|100.0|88.3|2|450|
|200|750|59.5|100.0|74.6|2|700|
|200|1000|48.0|100.0|61.9|2|950|
|200|1500|28.0|100.0|39.5|2|1450|
|200|2500|0.0|100.0|6.7|2|2450|
|200|5000|0.0|0.0|0.0|3|4950|
|400|100|92.2|100.0|100.0|2|50|
|400|250|81.0|100.0|100.0|2|200|
|400|500|64.0|100.0|84.6|2|450|
|400|750|49.0|100.0|67.2|2|700|
|400|1000|36.0|100.0|51.8|2|950|
|400|1500|16.0|100.0|27.0|2|1450|
|400|2500|0.0|100.0|1.4|2|2450|
|400|5000|0.0|0.0|0.0|4|4950|
|1000|100|86.4|100.0|100.0|2|50|
|1000|250|67.5|100.0|100.0|2|200|
|1000|500|40.0|100.0|73.6|2|450|
|1000|750|17.5|100.0|45.1|2|700|
|1000|1000|0.0|100.0|21.6|2|950|
|1000|1500|0.0|70.0|0.0|3|1450|
|1000|2500|0.0|0.0|0.0|4|2450|
|1000|5000|0.0|0.0|0.0|7|4950|

1kHz/500usでoptimistic40%、Q2で容量条件100%だが250us待ち上限付きは73.6%。1msでoptimistic0%、Q2容量100%、250us付き21.6%。位相格子外の連続位相では待ちの上限はD（表の最大はD-50us）。再試行は新permitを必要とする現契約では安易に独立試行とみなせない。周期同期やFIFO batchで結果は変化する。

## 設計・資源
#281のPC event slot 32Bを仮に追加 ingress queue に適用するとQ2/4/8で64/128/256B payload（同期、管理、実ABI除外）。既存queueを共用するなら追加量は異なる。1kHz+400Hzで500us占有は最大2イベント、1500usは3イベント、5000usは7イベント（周期仮定、burstなし）。500usを10Hzで実行する場合、全てCPU busyとした2core正規化上限相当0.25%、片core0.5%（lock待ちなら実CPU時間は異なる）。追加画像0B、queue append O(1)、drain O(q)。連続的な遅延を防ぐにはdrain処理の実行時間・入力間隔・他タスクの期限を別途評価する必要がある。姿勢精度の評価なし。例えば300deg/sの回転中、未処理500usは0.15degの角変化に相当するが、実姿勢誤差ではない。
owner直列化はスピンロック保持や割込停止と同義ではない。重い再伝播はlock外、独立センサ取得継続、queue超過はgapとして扱う。期限切れやcancelがqueue待ちで無視されないよう、commit前に保留中の制御イベントを適切に処理する契約が必要（本試験対象外）。通常制御の期限と初期化可用性を比較して採用判断する。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ad0cbb8573ecbb2965b3c01b28860e83d8922091/research/286_boot_owner_mailbox_transaction.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ad0cbb8573ecbb2965b3c01b28860e83d8922091/include/boot_replay_owner.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ad0cbb8573ecbb2965b3c01b28860e83d8922091/include/boot_timed_mailbox.hpp
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core、BMI270、カメラ30fps公称）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （短いcritical section、spinlock）

## 次
owner prepare/commit C++統合、制御イベント取消の線形化、実queue drainとjitter/同時batch・revision overflow、target WCET計測。3D視覚慣性融合・特徴共用も継続。今回はC++統合より先に高周期競合のモデルを選択。実スレッド、CI、ESP32ビルド、実機未検証。基本方針・本番ファーム変更なし。
