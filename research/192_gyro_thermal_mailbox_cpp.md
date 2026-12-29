# 192: 実姿勢型mailboxのowner/policy束縛と効果期限ゲート

2026-12-29 JST。開始main 52ac3aeb8d90668068ee8125f079d306af892d05。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、#191、transaction/slot/policy/lifetime/CIを確認。基本方針変更なし。

## 前回CIの確定
run 52432392492 は25 jobs全success（firmware/camera各envを含む）。専用job 162194929227のログを確認: g++ 13.3.0 C++11 -O2 -Wall -Wextra -Werror、およびASan+UBSanとも cases=3888 prepared=2448 accepted=222 advance=111 capture=144 preparedBytes=128 mailbox=96。#191 JS 5880条件も成功。これは#191コミット時のホスト結果で、実機または今回の新規APIの検証ではない。

## 実装
include/clone_pose_use_transaction.hpp にprivate nested Mailbox、commitMailbox、consumeMailboxを追加。旧PoseUseCommit/commit APIは残す。既存commit成功時のみ元Preparedに結び付くownerとpolicy snapshotを格納。公開出力を変更してもprivate mailboxの認可情報を書き換えられない。default mailboxは無効。consumerは同じ直列化領域でowner/policy/retainedを確認し、認可時刻 C <= now <= deadline U かつ effectUpperUs <= U-now を要求する。加算を避けるためUINT64_MAX近傍でもoverflowしない。失敗時out不変であり、false時に旧outを使ってはならない。commit失敗時の旧mailboxは独立に再検査する。コピーされたmailboxは失効可能なleaseではなく、同一boot/単一counter/正しいslot/外部直列化が前提。

## 検証
既存tests/clone_pose_use_transaction_host.cppに実ThermalPoseSnapshotでの972条件を追加（開始時刻3、事象9、消費時刻6、効果上限6）。default拒否、正常advance、置換、gap、owner変更、同一値policy再設定、close、stale、失敗commit後旧box、公開copy改変、UINT64_MAX近傍を含む。既存CI jobが同じファイルを通常/ASan+UBSanで実行する。
独立V8 BigInt計算では差分ゲートと無限精度加算oracleが972/972一致、期待採用99（正常advance33、失敗commit後の旧box33）。これはC++試験の期待値で、実行結果ではない。ローカルgit ls-remoteはDNS失敗。実装コミット4aaf8a3b68ad940aa02f6e8abb66c0a79c2cc3d8、回帰コミット41d1e8868508390792307a3b8c89a763c7b0adb9。後者のrun 52440176921 は確認時queued。

## 資源と精度
旧box 96B・policy snapshot 32B・owner handle 8B（既存PC sizeofから推定）、新box 136B相当（+40B、今回sizeof未測定）。追加画像0B、動的確保不要、O(1)整数照合と成功時96B出力copy。1kHz・200cycle/回の仮定なら片core 0.0833%、dual合計0.0417%（240MHz）。lock待ち・copy実時間・外部I/Oは未測定。#186の数値上限を保持し、角速度10rad/sなら追加100usの回転量は0.0573deg（一定角速度の理論）。効果上限が不明なら期限保証なし。dispatch後のgapに対する取消、exactly-once、ドライバへの実接続は別途必要。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52432392492
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/52ac3aeb8d90668068ee8125f079d306af892d05/include/clone_pose_use_transaction.hpp
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （高分解能時計、実行遅延上限を保証するものではない）
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/freertos.html （SMP、固定SDKとの差は別途確認）

次回: 新規CI実行結果とsizeof確認、実owner/slotと同一直列化領域でのmailbox消費、driverの効果上限/退役を検討。実並行処理・ESP32-S3新規API組込み・実機計測は未実施。

## 追記: 今回の実C++ CI確定
run 52440176921 / job 162221031024 のcheckout SHA 41d1e8868508390792307a3b8c89a763c7b0adb9 と実ログを確認。通常g++とASan+UBSan双方で `mailbox cases=972 accepted=99 advance=33 failedCommitOld=33 bytes=136`、既存3888条件もPASS。新box 136B は今回PC実測で確定（+40B）。他23 jobsは確認時実行中、2 jobs success。物理実機やESP上の新API実行ではない。
