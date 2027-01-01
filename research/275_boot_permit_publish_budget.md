# 275 静止初期化の公開期限とWCET余裕・期限切れ解放
2027-01-01 JST / V8合成契約試験 / 採用保留

## 問い・監査
開始main 3d574df724be3f6a5dd4252562b4c07bd7b19c12。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、#274と boot_permit.hpp / rest_window.hpp / async_imu.hpp / tilt.hpp / boot_permit_host.cpp を確認。#274の候補applyは渡されたnowで期限・gyro鮮度を検査し、その後candidate.reset/gyro/freshとlive/provenanceコピーを行う。nowと実際の公開時刻は異なる。単一ownerでイベントを直列化しても、プリエンプション等による経過時間はゼロとは限らない。現行本番mainの欠陥ではなく実験headerの未設計範囲。さらに無入力でcollecting/pendingのまま期限を過ぎると、beginがidleでないため新規許可を拒否する。期限切れ解放をowner操作にする候補を検討。

## 契約と方法
時刻us、s=begin、h=外部保証終了、r=ready、t=現在。公開期限D=min(h,s+3000000,r+20000)（inclusive）。t>=s,r、t<=Dを確認した後、余裕min(h-t,3000000-(t-s),20000-(t-r))を算出すればuint64加算overflowを避けられる。比較する3方式:
- entry: #274の時刻判定だけを代理化。
- reserve: entry時点で準備200us+最終公開20usの仮定余裕を確保。
- late: ローカル候補準備後に再読時刻で20usの仮定余裕を確認し、それから公開。liveと出所は同じownerの単一論理commitに含める。実際に別タスクが読む公開方法は未実装。
oracleは開始時刻が有効かつ実公開時刻<=D。準備時間0/20/100/200/1000/5000us、公開tail 0/10/20/21/100/1000us。開始・ready・保証終了・残余期限を境界値で掃引し、人工的uint64上限近傍も含む。正規ESP timerは符号付き64bitであり、この上限試験は算術契約のストレス試験。時刻や処理時間は全て合成で、確率分布・実機WCETではない。

## V8実行結果
tests/boot_permit_publish_budget.js（blob 24890645a9b5b02a0ac2439c35d16f0d3ee9428e、commit b4f72b0485882ecce2fd790840beaa29ee848fca）。50,040条件、146,974 checks PASS（うち期限切れ述語2,896比較）。再現: node tests/boot_permit_publish_budget.js 。今回はV8で実行、Node CLI未実行。
表内は「許可総数/期限違反許可/期限内なのに拒否」。boundedは準備<=200、tail<=20、overrunはそれ以外。tailBoundedは準備超過を含むtail<=20の部分集合（他行と重複）。
|条件|件数|oracle許可|entry|reserve|late|
|---|---:|---:|---:|---:|---:|
|bounded|16944|2339|5156/2817/0|1296/0/1043|1944/0/395|
|overrun|33096|1608|10296/8688/0|2592/1284/300|2304/720/24|
|tailBounded|25160|2543|7730/5187/0|1944/444/1043|2124/0/419|

boundedでlateはreserveより期限内許可648件増（1296→1944）、誤拒否1043→395（62.1%減）。tailBoundedでは準備時間が仮定を超えてもlateの期限違反0。一方tail自体の上限が破れるとlateも失敗する（overrunで720件）。単なる再読はリアルタイム保証ではない。
期限切れ解放候補: collectingはt<sまたはt>min(h,s+3s)、pendingは追加でt<rまたはt-r>20msでidleへ。期限ちょうどは未失効。epoch/消費済seqを維持し、新規beginの前にもownerが評価。時計逆行時はfail closedとし、別途epoch更新が必要。実際の状態遷移・再開始や欠測による早期解放は未試験（今回は述語のみ）。
取消の有効点はownerで処理した順序と公開の論理commit。試験末尾の7点は単純な順序の例示（同時刻では取消優先と仮定）、実キュー/並行raceの試験ではない。未到着取消を知ることはできない。送信時刻保証が必要なら別途プロトコル設計。

## 資源・設計判断
追加永続状態0B候補（既存s,h,rを再利用）、追加画像0B。候補AsyncTilt一時104Bは#274 PC sizeofであり実機スタックではない。残余計算は3差・2minと境界比較、O(1)。仮に追加判定100cycles、最大1000回/sなら全2コア時間0.02083%（100000/480MHz）、時計読取/ロック/キュー/割込み込みではない。20usは片コア240MHzで4800cycles相当だが壁時計の上限保証ではない。通常1kHz姿勢伝播に追加判定を入れず初期化中owner操作だけで行う案。ESP-IDF 4.4のesp_timer task callbackは高優先度タスクやSPI flash処理により遅れるためタイマー発火を期限保証と同一視しない。準備後の再読と短い公開区間を候補とし、実機では割込み・無線・画像/PSRAM負荷込みでtailと時計読取費用を測り、上限の根拠がない場合は保証と呼ばない。外部の物理的静止保証自体の誤りも検出できない。姿勢精度・C++統合・CI・ESP32・実機未検証。Git直接接続はDNS失敗、GitHub APIで取得・保存。

## 原典
- 固定開始ソース https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/3d574df724be3f6a5dd4252562b4c07bd7b19c12/include/boot_permit.hpp
- ESP-IDF v4.4 https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html
- M5Stack https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core、BMI270、GC0308）。外部コード転用なし、外部文書commit未固定。

次回: opt-in C++候補のprepare/commit分離、owner期限切れ解放と新seq再開、取消処理順/公開snapshotの検証。実機tail計測、初期P/系統誤差、3D/1kHz、視覚特徴共有。基本方針・本番ファームウェア・既存BootPermitは変更しない。
