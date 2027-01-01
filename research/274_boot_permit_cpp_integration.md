# 274 外部静止許可とRestWindow/AsyncTiltのC++11接続
2027-01-01 JST / ホスト実コード・合成時刻 / 採用保留

## 問いと監査
開始main cab783d636962976f6287a90b3a5a51fc70307d5。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、#272/#273、実ソースを確認。#272のJS代理 Permit.finish(first,last,now,ready) は処理中の許可を無条件で取り出して消費する。取消後の新規許可に遅延した旧完了が到着する場合は完了側のepoch/seq照合が必要（代理モデルの未検証範囲であり、現行mainのバグとはしない）。#273のfeedCoveredは両streamの実host-read spanを要求するが、許可終了・適用時刻・取消・世代は別管理が必要。

候補 include/boot_permit.hpp: (epoch,seq) をbegin/feed/cancel/applyで照合し、成功したbeginでseqを消費。epochは単調増加・再利用禁止。同一ownerで処理、保証開始から100ms以内・残り2s以上で開始、3s上限と保証終了以前の観測/適用を要求。RestWindow::feedCoveredをそのまま使用し、ready後は最後の実gyro時刻を保存。applyで20msの既存gyro鮮度制約と期限を再検査し、ローカルAsyncTilt候補をreset/gyro/fresh成功後にliveと出所へ反映する。出所は現在品質や絶対yaw保証ではない。古いkeyは現トランザクションを消費しない。pending後の追加feedは保守的に拒否し破棄する。既存mainとfeedは不変。

## 実行・結果
Git直接接続はDNS失敗。GitHub APIで取得した実headerをPCに再現し、git hash-objectで3原典一致: tilt.hpp 94f05cf1b9e693500867fb9caddfbe74885fafbd、async_imu.hpp fcfe9b533db9d7fbc9d77a13a8fe2d115720353d、rest_window.hpp 6b3fb753d8831446872c053afe5747c9cdb7e0f6。
g++ Debian 14.2.0-19、C++11 -O2 -Wall -Wextra -Werror、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer で実コンパイル/実行。出力一致、全assert PASS、sanitizer診断なし。再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_permit_host.cpp -o /tmp/boot_permit_host && /tmp/boot_permit_host
合成gyro 200Hz/accel 100Hz、10整数ms位相、保証終了4条件(開始後2000/2010/2020/3000ms)、適用遅延6条件(-1/0/1/10000/20000/20001us)、イベント5条件(なし/取消/reset/旧key callback/pending中追加feed)の均等直積1200条件。
|指標|結果|
|---|---:|
|適用成功（期待条件一致）|178|
|適用拒否（期待条件一致）|1022|
|旧key取消/適用の拒否を確認した条件|240|
|拒否時のlive姿勢・出所変更|0|
|適用成功時のgyro時刻改変|0|
成功全件で既知30deg傾斜の重力方向x成分誤差<1e-6、snapshotはready時刻を保持。別途取消直後の再開始・古いcallback/feed・再利用epoch拒否も検査し、新seq=8で成功。実験は固定センサ値、現実の発生率・姿勢RMSE・故障率とは解釈不可。false physical grantは依然通り得る。
候補header blob c1cd5f32612c40a77b3bb073726c83ea80949d7a (commit 4e2ead4d7bcbcccceaecbd1653f9f7106e093707)、試験blob 7e32024ad1957b6b051b73d0abfd688d1da91def (commit 760dfa94f3adc69735b954d1545e62e1e824377c) はmain取得でPCコンパイル原文と一致確認。

## 資源・限界
PC sizeof BootPermit=176B（RestWindow=88B内包、置換なら+88B、別途出所BootKey=16B）、apply時の一時AsyncTilt=104B（実スタック消費はコンパイラ依存）、画像/履歴追加0B。校正中のみ1000 feed/sに60cycles追加と仮定すると60000/480MHz=0.0125%の全2コア時間、実測ではない。通常姿勢予測には候補追加演算なし。applyのreset/gyroコスト、キュー/ロック/認証/時刻変換は別計測。
20msは既存の鮮度条件であり、その間に生じる運動を補償する保証ではない。出力はready時刻の状態。単一ownerと同一の非減少host-read時計、信頼された外部発行元が前提。実際の並行race、取消の伝送遅延、時刻読取から公開までの実行時間、別タスクへの原子的snapshot、epochの再起動永続化、イベントキューの時系列保証とpending中の欠測/処理停止は未設計。期限境界のWCET余裕を次に検討する。ownerが全イベントを直列処理するモデルで、thread-safeとは主張しない。動的外乱、姿勢推定精度、CI/ESP32 target・実機未検証。

## 原典
- 固定開始ソース: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cab783d636962976f6287a90b3a5a51fc70307d5/include/rest_window.hpp
- ESP-IDF 4.4 https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html : 起動基準us、deep sleep後ゼロ。
- OpenVINS https://docs.openvins.com/classov__init_1_1StaticInitializer.html : 静止前提と一定加速度での失敗。外部ソースのcommit固定・転用なし。
- M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz dual core、BMI270、30fpsカメラ。現物リビジョン未確認。

次回: apply時刻から実公開までのWCET余裕、owner event queue/取消の優先順、出所と現在品質の独立snapshot、期限切れpendingを明示的に解放する機構。初期P/系統誤差、視覚特徴共有、3D/1kHz、実機検証。基本方針と本番mainは変更しない。
