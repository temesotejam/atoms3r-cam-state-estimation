# 277 BootPermitの公開直前再判定とkey付き期限解放
2027-01-02 JST / PCホスト合成試験 / 採用保留

## 問い・前提
#276の期限ヘルパーを実BootPermitへopt-in接続できるか。開始main 9590bfc05127d9cdbea403fdce0275d3348aeab6。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#276、boot_permit/rest_window/async_imu/tilt/boot_deadline、既存boot_permit_hostを確認。旧apply/feed/mainファームの動作は変更しない。Git直接接続はDNS失敗、GitHub APIを使用。PCで復元した5ヘッダーの変更前Git blob SHAは開始mainと全一致。

## 実装
applyTimedはmatching pendingのみ消費し、clockでentryを取得、bootDeadlineでtail込み判定、ローカルAsyncTilt候補を準備、lateを読み直し、逆行と期限を再判定後にliveとprovenanceを代入。失敗時は両者不変。expireは元のepoch/seqを受け取り、collecting/pending別にbootExpiredを確認し、失効時のみidleへ戻す。消費済みseqを維持する。時計はイベント処理時点の共通usを使用。ownerの直列処理、clockの非再入・非例外が契約。readerもowner経由または適切な排他が必要。clock間逆行のみ検出し、全イベント時刻の単調性はownerの責務。expireはポーリング/通知を自動生成しない。取消がqueue内に到着しただけでは適用を阻止できず、実行順はownerの契約。公開tailは測定で根拠を与える必要があり、上限超過はこのAPI単独で防止できない。

## ホスト再現
g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_permit_timed_host.cpp -o /tmp/boot_timed && /tmp/boot_timed
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/boot_permit_timed_host.cpp -o /tmp/boot_timed_san && /tmp/boot_timed_san

g++14.2.0で上記相当（同じファイルを単一ディレクトリに配置）を実行、両結果一致、sanitizer報告なし。変更後ヘッダーと試験blobはPCとGitHub一致。合成200Hz gyro/100Hz accel、2s固定静止観測。独立絶対期限oracle（小さい時刻なので加算可能）で外部保証残余5×entry9×準備6×tail3=810条件、expiry 2 phase×3境界=6条件を比較。
- applyTimed成功197、拒否613（entry拒否498、late拒否115、うち逆行52）。
- 197成功全件で仮定tail終了時にsnapshot fresh。613拒否全件で元の姿勢/出所を維持。旧keyのapply/expire、同seq再使用拒否、新seq開始/取消を各810件検査。
- expiry境界6件で期限直後のみ解放。全assert PASS。実際の確率・時間分布を示さない。
- 既存boot_permit_host再実行、CI、ESP32ビルド、実機未実施。

## 資源・制約
PC sizeof BootPermit 176B（#274と同じ）、AsyncTilt 104B（候補一時オブジェクト、旧applyと同等）。追加永続RAM 0B、画像バッファ0B。applyTimed成功経路は時計2回、期限述語2回、逆行比較1回。expire O(1)。仮に期限述語100 cycles/回、毎秒10回の適用と1000回のexpire、expireも100 cyclesと仮定すれば102000 cycles/s、240MHz片コア0.0425%、2コア合計0.02125%。時計・候補計算・コピー・排他・割込みを除く理論試算。通常伝播で呼ばなければ追加演算0。20us=4800 cyclesは実行時間の保証ではない。姿勢精度自体は改善を測定していない。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/9590bfc05127d9cdbea403fdce0275d3348aeab6/include/boot_deadline.hpp
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （64bit us、deep sleep復帰でゼロ）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （前回原典）
- https://docs.m5stack.com/en/core/AtomS3R-CAM
外部コード転用なし、外部文書commit未固定。

## 次回
ownerの取消/期限通知順序と原子的snapshot（初期化出所と現在品質を分離）、旧回帰/CI/target、tail計測、3D/1kHz/カメラ共有。物理静止保証の真偽・実機姿勢精度は未検証。
