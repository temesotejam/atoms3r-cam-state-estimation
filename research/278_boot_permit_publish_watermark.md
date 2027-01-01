# 278 BootPermitの公開時刻逆行と連続性watermark
2027-01-02 JST / PCホスト合成試験 / 採用保留

## 問い・ソース監査
#277 applyTimedの期限保証は、稼働中の姿勢出力の時刻単調性も保証するか。開始main 25186460bf61f19664d7b419f9f6803b8accdd2d。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#277、既存5ヘッダーと#277試験を確認。#024–026/#129–131の履歴・snapshot、#165/#180–192の品質/owner契約と重複しないよう、今回はBootPermit固有の再初期化境界を切り分ける。

applyTimedはready_で候補AsyncTiltをseedし、entry/lateの時計順序と公開期限を検査してliveへ代入する。現在liveや最後に公開されたstateUsとの比較はない。BootPermitへの追加feedは契約外だが、別の稼働中liveへのgyro更新をownerが継続してから適用する統合案では、期限内でも同じ出力連続区間の時刻が逆行し得る。これは既存診断mainでの発生を確認したものではなく、将来統合時の反例。明示resetで新しい連続区間を開始する場合とは区別する。

## ホスト再現
Git直接接続はDNS失敗。GitHub APIで取得した5ヘッダーをPC上で復元し、git hash-objectが開始mainのblobと全一致したことを確認。
- async_imu.hpp fcfe9b533db9d7fbc9d77a13a8fe2d115720353d
- boot_deadline.hpp ee763ef1a85f3f3481564846e7f6b05718842848
- boot_permit.hpp 3bb6c0099dd4babd0696d27f635ce1d8e0d220f5
- rest_window.hpp 6b3fb753d8831446872c053afe5747c9cdb7e0f6
- tilt.hpp 94f05cf1b9e693500867fb9caddfbe74885fafbd

g++14.2.0で通常C++11 O2 -Wall -Wextra -Werror と O1 ASan/UBSan（-fsanitize=address,undefined -fno-omit-frame-pointer）を実行。両方同一出力、sanitizer報告なし。再現コマンド（repo root）:
    g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_permit_publish_watermark_host.cpp -o /tmp/boot_watermark && /tmp/boot_watermark
    g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/boot_permit_publish_watermark_host.cpp -o /tmp/boot_watermark_san && /tmp/boot_watermark_san

2s静止fixture(200Hz gyro/100Hz accel)の完了readyからdispatchまで0–20000us/100us刻み、準備遅延0/200/1000us、公開tail仮定20us。別liveはreadyから1/2.5/5/10ms周期で更新し、dispatch時点のstateUsを最後の公開時刻とする。公開後のreaderは直列の値コピーで模擬。期限の独立oracleはdelay+prep+tail<=20000。候補policyはready<lastPublishedUsならmatching cancelで消費し、そうでなければapplyTimedする。テストblob 38a8088cf4e31b5c1fbb0549aba3edce21cdd37c、GitHub保存内容一致確認。

| gyro周期 | 期限内成功 | うち時刻逆行 | guard成功 |
|---|---:|---:|---:|
| 1ms | 588 | 558 | 30 |
| 2.5ms | 588 | 513 | 75 |
| 5ms | 588 | 438 | 150 |
| 10ms | 588 | 288 | 300 |
| 合計 | 2352 | 1797 | 555 |

全2412条件。最大逆行19000us。guardは逆行0、拒否時は元のstateUsと初期化出所保持、同seq再使用不可。guardで先にcancelした1857条件には期限でも拒否される60条件を含む。期限内成功の76.40%を拒否するため可用性代償が大きい。この比率は等間隔合成条件の割合で実環境発生確率ではない。姿勢真値誤差、動的外乱、実クロック、実並行処理は未評価。テストのready/lastはfixtureで与えるため実owner APIを実装した結果ではない。旧回帰・CI・ESP32ビルド未実施。

## 設計候補（採用保留）
1. 起動中にまだ連続姿勢を公開していなければ現行初期化を維持。運用中は最後の公開stateUsをfresh失効後も保持し、同じ連続区間内でreadyがこれより古い候補を棄却する。stateUsが等しい場合も初期化による姿勢ジャンプはあり得る。liveが未公開でさらに進んでいる場合は、内部時刻/処理済み標本watermarkも別途検査する。
2. 意図したresetでのみ新たな出力連続区間IDを発行し、過去の姿勢履歴、視覚ticket、reader保持値を同時に無効化する。BootKey.seqは初期化の出所であり、連続区間ID/現在の鮮度/観測可能性の代用にしない。
3. 連続出力を維持しながら適用するならready以降の実標本を時刻順・新しいbiasで再伝播し、現liveの処理済み時刻を追いつく。gyroのみなら加速度/視覚補正の再現は保証しない。欠測・epoch・校正revision・最終deadline・WCETを再検査する。古い値の時刻だけを現在に付け替えない。
4. owner内で候補準備、最新watermark/取消/期限検査、姿勢と出所/現在品質を一体公開し、readerは同期付きコピーを取得。異なるコアでの割込み禁止のみでは排他にならない。queue到着時点とownerでの取消確定は区別し、遅延取消保証の必要性を別途定義する。

## 資源試算
watermarkを新設する場合uint64_t 8B＋有効フラグ1B（配置padding込みはABI依存）、既存の公開管理を再利用すれば追加永続RAMは不要な可能性。連続区間ID新設時は別途8B。候補guardはO(1)、通常伝播で判定しない。仮に1判定100cycles/1000Hzなら240MHz片core0.04167%/2core合計0.02083%、実測ではない。画像バッファ追加0B。
20ms以内に1kHz gyroを保存する固定長履歴を新設する場合、ready後最大20標本（周期固定・欠測なし・端点ready別保持）、各uint64_t時刻+Vec3=20Bの主要値、8B alignment仮定24Bなら480B。head/count、accel、品質、revision、排他等は別。既存履歴共用を優先。再伝播は最大20 gyro stepのO(N)、1step 500cyclesと仮定すれば10000cycles/240MHz=41.7usであり、20us tail枠には入らないため準備側へ置き、最終公開時の再確認が必要。実行時間の保証ではない。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/25186460bf61f19664d7b419f9f6803b8accdd2d/include/boot_permit.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/25186460bf61f19664d7b419f9f6803b8accdd2d/include/async_imu.hpp
- https://docs.px4.io/v1.14/en/advanced_config/tuning_the_ecl_ekf （遅延融合時刻からbuffered IMUで現在時刻に伝播する設計例。今回の候補の精度保証ではない）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （SMP排他）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core）
外部コード転用なし。外部文書のcommit未固定。

## 次回
同一連続区間の公開・内部watermarkと明示resetを分離したowner API、遅延適用時の履歴再伝播/失効の比較、取消順序と同期snapshot、初期化出所/現在品質分離、3D/1kHz・画像共有、実機WCET。今回、本番コード・既存ヘッダー・方針は変更しない。
