# 279 BootPermit再伝播に必要な非同期IMUイベントの保存契約
2027-01-02 JST / C++11 PC合成試験 / 採用保留

## 問いとソース監査
#278の時刻逆行対策として、初期化候補を現在の処理済み時刻まで進める際に、gyro履歴または成功した補正だけを保存すればAsyncTiltの順序付き処理を再現できるか。開始main 49fd90e24179ca5d74a8b15edea34b6b2996684e。README/AGENTS/PROJECT_POLICY/TINY_NN・進捗索引・#278・BootPermit/RestWindow/AsyncTilt/Tilt/CloneGyroHistory・#278テストを確認。#127–128のgyro出力専用replay、#156–164の温度replay、#227–231の視覚replay予算と区別し、今回の焦点はBootPermit seed直後の加速度イベントの副作用。

AsyncTilt::accelはadvance後、have_a_とa_を更新してからTilt::accelを呼ぶ。Tilt::accelはta_を更新してから初回・間隔・normを判定する。従ってfalseは「何も変更しなかった」と同義ではない。初回観測は次回補正のdtを定める。norm不適合でも状態時刻や次回補正間隔が変わり得る。gyroだけを記録すると補正だけでなくstateUsも欠落する。CloneGyroHistoryは16標本の端点補間であり、AsyncTiltの左保持（ZOH）および非同期accelによる区間分割をそのまま再現するものではない。#127で容量制約は既出なので今回は新規容量試験と称さない。

## PC再現
Git直接接続はDNS失敗。APIから取得した以下のヘッダーをローカルに復元し、git hash-objectが開始mainと一致。
- async_imu.hpp fcfe9b533db9d7fbc9d77a13a8fe2d115720353d
- tilt.hpp 94f05cf1b9e693500867fb9caddfbe74885fafbd

g++14.2.0 C++11 O2 -Wall -Wextra -Werror、およびO1 ASan/UBSanで同一出力、sanitizer報告なし。テストblob a52f5cb7c88bed32d84ac2dcf7c6cff31fb28005。
    g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_replay_event_host.cpp -o /tmp/boot279 && /tmp/boot279
    g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/boot_replay_event_host.cpp -o /tmp/boot279san && /tmp/boot279san

同じ初期姿勢・bias・ready時刻gyroから開始する4実インスタンス（逐次入力基準、全イベント再生、成功戻り値のみ、gyroのみ）を比較。BootPermit自身の統合は未実施。gyro周期1/2.5/5/10ms、accel周期2.5/5/10ms、位相0/半周期、norm外れなし/3回に1回/交互、観測終端0.5–20ms（0.5ms刻み）、角速度交互符号1/6rad/sの計5760条件。等時刻はgyro先行、欠落・時計逆行・epoch変更なし。基準のfalse accel 6952件中4186件でstateUsが進んだ。次回補正可否も変化し得る。姿勢差は符号不変のクォータニオン角距離（deg）、1e-5deg超をカウント。

| 再生方式 | stateUs/gyroUs不一致 | corrections不一致 | 姿勢差>1e-5deg | 最大姿勢差 |
|---|---:|---:|---:|---:|
| 全イベント | 0 | 0 | 0 | 0 |
| true戻り値のみ | 686 | 2616 | 3065 | 1.730159348deg |
| gyroのみ | 1380 | 2616 | 3065 | 3.129560517deg |

全イベント方式は同一演算順を再生する決定論的回帰であり、独立真値との精度検証ではない。姿勢差は基準との不一致であって物理誤差ではない。異なる初期姿勢・biasでは補正の可否も再計算すべきで、旧liveの戻り値による保存フィルタはさらに不適切。全イベント再生は安全な公開、欠測検出、連続姿勢（ジャンプなし）、期限、実並行性をまだ保証しない。

## 設計候補・資源
- ready時刻のseedを別保持し、後続の入力イベントをowner順に保存（補正成否とは独立）。再生は同じZOH・等時刻順・accel判定を使う。候補内で判定を再実行し、falseを一律致命失敗にしない一方、fresh喪失は棄却。欠測/overflow、時計domain、epoch、calibration revision、未処理イベント、取消、publish/internal watermarkを検査し、候補からのみ公開。視覚等の他補正は別途再現または明示reset。履歴を現在時刻に付け替えない。
- 観測上限20ms・固定周期gyro1kHz/accel400Hzではready後最大28イベント（PC試験最大28）。EventはPC sizeof24B、同配置なら672B。32slotなら768B + metadata（ABI依存）。既存の生イベント共有が可能なら追加RAMを削減。burstや準備中の追い付きには追加枠または拒否が必要。画像追加0B。
- O(N)再生、最大28イベント処理（gyro伝播・accel伝播/補正は内部で別演算）。仮にイベント平均500/1000/2000cyclesなら240MHz片coreで58.3/116.7/233.3us、20us公開tail内には置かず準備へ。毎秒10回の最大長再生なら2core合計0.0292/0.0583/0.1167%。通常時の追加ログが1イベント100cyclesなら1400events/sで2core合計0.0292%。すべて仮定、コピー・排他・PSRAM・割込み・WCET別、測定ではない。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/49fd90e24179ca5d74a8b15edea34b6b2996684e/include/async_imu.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/49fd90e24179ca5d74a8b15edea34b6b2996684e/include/tilt.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/49fd90e24179ca5d74a8b15edea34b6b2996684e/include/boot_permit.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/49fd90e24179ca5d74a8b15edea34b6b2996684e/include/clone_gyro_history.hpp
- https://docs.px4.io/v1.15/en/advanced_config/tuning_the_ecl_ekf （センサ別FIFO・遅延融合とIMUによる出力伝播の例。今回のフィルタの同等性を意味しない）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core）
外部ソースの転用なし。外部ドキュメントのコミット未固定。

## 次回
固定長ownerイベント履歴とBootPermitの候補準備・再生・期限再検査、欠落/overflow/等時刻順序/epoch/取消/状態品質の契約、明示resetと連続区間分離。3D/1kHz・特徴共有・実機負荷を優先。今回はテストと文書のみ。本番・既存ヘッダー・基本方針は変更せず、CI・ESP32ビルド・実機未検証。
