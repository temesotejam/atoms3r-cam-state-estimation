# 162: 温度付きIMU入口とrebase後の先頭・末尾欠落

2026-12-27 JST。開始main 4e34d44129bf475627a64d1d11aa92b590c1c301。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、135/136/161、実clone_imu_ingress、thermal history、owner rebaseを確認。基本方針・本番・CIは変更しない。

## 問い・実装
旧CloneImuHistoryIngressはlastSeq=0なら初回の連番飛びを無視する。空のhistoryでは前区間が存在しないが、thermal rebaseは旧境界のraw gyro seedを1件保持する。新epochの1番が欠け2番が最初に届くと、時間差がmaxGap以下でも欠落区間を誤って積分し得る。400Hzで1件欠落なら5ms、maxGap7msをすり抜ける。新候補は新epochの最初もseq-lastSeq==1を要求し、それ以外をbrokenとしてhistoryへ渡す（標本自体は受理）。受理失敗ではlastSeqを進めない。新epochをキューから自動採用しない。historyのreset/rebase後にownerがadoptする。温度補正値と観測時刻をraw gyroと一緒に運び、欠測/保持をgyro欠落と区別する。

最後の標本欠落は次標本がないと連番から発見できない。producerが停止ACKに最後の取得試行seq（成功sendのseqではない）を含め、ownerが同一epoch・FIFO空を確認した後、tailCompleteで最終受理seqと比較する。これは未受理末尾の検出であり、過去の全区間が正常、または停止中に運動/標本欠落がないことの証明ではない。先頭seq=1でも停止中の連続性が不明なら明示brokenまたは再初期化が必要。停止ACKの世代/要求nonce照合、producer停止中のデバイスFIFO、再開、実キュー、画像ACK、姿勢と公開状態の調停は未実装。tailComplete単体は同期原語ではない。

## ホスト回帰（実行済み）
g++ 14.2.0 C++11 -O2 -Wall -Wextra -Werror、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer で成功。実thermal historyをGitHubから取得、PC git hash-objectとblob bf2dd43490b8b2bb87197abebb15993d442896f8 が一致。
- 200/400/1000Hz、各8標本の全256欠落mask: 768条件、3072受理区間、先頭欠落381条件、末尾欠落384条件。各区間のgap/正常、callback 0/1回、旧epoch、不正温度時刻、重複seq、ACK比較をassert。正常区間の補正角速度0.18rad/sも検査。20ms maxGapを使い、時刻制約だけに依存しない連番検出を確認。
- 温度未取得/保持期限超過、厳格拒否と継続品質、明示gyro discontinuityも確認。
- 新header blob e78ec1e1d33187622037c6c82618eca17ac2bf24、test blob 9e49ba01fcbc1bec57fde52743da9af70580012b とPCで試験したファイル一致。
- 再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_thermal_imu_ingress_host.cpp -o /tmp/thermal_ingress && /tmp/thermal_ingress

## 資源
PC sizeof(record)=64B、ingress=16B、history=784B。従来record=40B（135 PC値）なので16件FIFOのpayloadを置換する場合640→1024B、+384B（lock/indices別、target ABI未確認）。400Hzで追加の論理コピー量は24B×2×400=19.2kB/s、1000Hzで48kB/s。追加演算は連番比較/減算、既存履歴の温度検査。仮に追加100cycles/標本を400Hzで消費する場合、240MHz×2合計0.00833%（仮定、実際のcopy/lock/OS/センサ処理未計測）。画像buffer追加0B。実キューは本回未実装、精度・姿勢RMSEの実測なし。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、2026-12-27確認）
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/freertos.html （SMP、2026-12-27確認。現行文書であり固定SDK版の動作証明ではない）
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html （通知の契約、2026-12-27確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4e34d44129bf475627a64d1d11aa92b590c1c301/include/clone_imu_ingress.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4e34d44129bf475627a64d1d11aa92b590c1c301/include/clone_thermal_gyro_history.hpp

## 制約・次
PC git ls-remoteはDNS失敗、必要headerのみ連携経由で取得しhash確認して試験。161の全owner C++回帰は依存一式を取得できず未実行、main開始点のpush workflow検索は0件。次は161回帰実行とCI登録、温度record固定FIFO実装、stop ACKのnonceと最終取得試行seq・時刻、停止期間の欠落/再初期化条件、実nominal kernel比較、温度/視覚同時欠測。実機・実RTOS・実画像・ESP32-S3ビルド未検証。
