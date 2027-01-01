# 276 公開期限・期限切れ判定のC++11独立カーネル
2027-01-02 JST / PCホスト合成試験 / 採用保留

## 問い
#275の合成JS契約を実装可能なC++11の符号なし64bit算術へ切り出す。開始main dc7dc9b88c08af3d9f05346cf102da15f5441a36。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#275、boot_permit.hpp、rest_window.hpp、async_imu.hpp、tilt.hpp、boot_permit_host.cppを確認。既存BootPermitは変更せず、次回のprepare/commit接続用の独立ヘルパーを追加する。Git直接接続はDNS失敗、GitHub APIで読み書き。コンテナのg++14.2.0で新規ヘルパーと試験を実行。

## 実装
bootExpiredはcollectingで開始逆行・外部保証終了・開始後3sを検査し、pendingでready逆行・20ms超過も検査する。bootDeadlineは失効していないことを確認した後、end-now、3s-(now-start)、20ms-(now-ready)の各残余時間とtailを比較する。加算によるuint64 overflowを回避。期限ちょうどはtail=0で許可。ヘルパー自身はepoch/seqや時刻の単調性全体を管理しない。前回読んだ時刻からの逆行検出は別途ownerの責務。

## 再現
g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_deadline_host.cpp -o /tmp/boot_deadline && /tmp/boot_deadline
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/boot_deadline_host.cpp -o /tmp/boot_deadline_san && /tmp/boot_deadline_san

両方実行し同一結果、assert違反・sanitizer報告なし。oracleはホストの__int128で絶対期限を計算する。対象実装には__int128を含めない。開始時刻0/1s/uint64上限近傍、ready/end、境界時刻、準備時間0〜1000us、公開tail 0〜100usを掃引。表現不能な時刻は除外。実際の時間分布・確率ではない。

|指標|結果|
|---|---:|
|期限判定比較|10936|
|失効述語比較|816|
|開始時のみ確認の期限違反|1104|
|開始時とlate判定両方を通過|1995|
|実tail<=20usのlate期限違反|0|
|実tail>20usのlate期限違反|6|

さらに3つの境界assertとboundedLateBad==0を検査。合計11752件のoracle比較。開始時のみの違反1104はtail超過も含むため、0との同一部分集合比較ではない。実tail超過の6件は最終公開のWCET根拠が依然必要なことを示す。

## 接続案と資源
ownerがentryを検査、ローカルAsyncTilt候補を準備、late時刻を読んでbootDeadlineを呼び、成功したらliveとprovenanceを公開する。失敗ならlive不変、消費済みseqを保持。期限切れreleaseもownerで直列化し、begin前にbootExpiredを検査する。別タスクは同じロックで守る値コピー等を用い、排他取得後に最終時刻を読む設計を検討する。ロック待ちをtail上限の外に置き、ロック内の時計読み取り以降からreader可視化までを測る。ESP-IDF SMPでは片コアの割込み禁止だけで他コアとの排他は成立しない。高優先度ISR等の影響も含めて実測する。

ヘルパー追加永続RAM 0B、追加画像バッファ0B、O(1)。ソース上は最大5つの差演算と8比較（コンパイラ最適化前、短絡あり）。仮に100cycles/判定、1000回/sなら240MHz片コア0.0417%、2コア合計0.0208%。時計/排他/コピー/割込みは除外。20usは片コア4800cycles相当だがWCET保証ではない。通常の姿勢伝播に呼ばなければ追加負荷なし。姿勢誤差そのものは測定していない。外部静止保証の物理的真偽は依然別問題。

## 原典
- 固定開始コード https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/dc7dc9b88c08af3d9f05346cf102da15f5441a36/include/boot_permit.hpp
- ESP-IDF v4.4 https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html
- ESP-IDF v4.4.5 SMP https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html
- M5Stack https://docs.m5stack.com/ja/core/AtomS3R-CAM
外部文書のcommit未固定、外部コード転用なし。

## 次回
BootPermitへのopt-in applyTimed/expireと既存回帰の接続、旧seq拒否・取消順・時計逆行・原子的snapshotの試験。ESP32ビルド、CI、実機tail、姿勢精度、3D/1kHz/視覚共有は未検証。既存ヘッダー・本番ファームウェア・方針を変更しない。
