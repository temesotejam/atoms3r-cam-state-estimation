# 295 連番が連続していても消費できないIMUイベントの厳格再生
2027-01-02 JST / C++11 x86_64ホスト合成試験 / 採用保留

## 問い・監査
開始main cd81ceff1937db84e1607d726da357e9bcedd6a8 のREADME、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#279/#281/#294、BootEventRing、AsyncTilt、Tilt、BootReplayOwner、BootAtomicState、BootPoseCommitPolicyを確認。#294の通常commit拒否後の再生では連番・時間・容量が揃っても、旧replayがgyro/accelの戻り値を捨てるため、NaNや同一ストリーム同時刻重複が暗黙に無視され、最後のfresh snapshotだけで成功する反例がある。#279で確認した正常なaccel false（初回、norm/dtゲート）とは区別する。連番は物理観測の有効性を保証しない。#168の公開coalescingとは別問題。

## opt-in C++11候補
AsyncTiltにlastAccelUs accessor（永続状態追加なし）。BootEventRing::replayCheckedは既存の範囲preflightを利用し、有限値、gyro成功、accelのストリーム内時刻増加・消費時刻・当該時刻snapshotを検査。有限でnormゲート外のaccelも、正しく消費されて状態がfreshなら許容する。初回accelの補正falseも許容。同時刻のgyro/accelは別ストリームなので許容。失敗時はローカルworkを破棄する。旧replayはテンプレートfalse経路で従来の意味を残す。欠測扱いの判断は上位ownerに委ね、今回の厳格経路はまだ呼び出していない。重複/NaNを連続性失敗とするのは保守的な設計候補（特にaccel無効値をgyro欠測と同一視するかは未確定）。時刻の量子化で実際に別のサンプルが同値となる場合は物理時計/sequenceの設計を再評価する。

## 実行結果
既存3ヘッダーをAPIから取得・ローカルに復元し、変更前git hash-objectが全一致: async_imu.hpp fcfe9b533db9d7fbc9d77a13a8fe2d115720353d、tilt.hpp 94f05cf1b9e693500867fb9caddfbe74885fafbd、boot_event_ring.hpp 5411bdc0981164c0e361c2fb8e42bce176032e57。g++ Debian 14.2.0-19 C++11 O2 -Wall -Wextra -WerrorおよびASan+UBSan O1で同じ結果、sanitizer報告なし。
    g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_event_checked_host.cpp -o /tmp/ase295test && /tmp/ase295test
    g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/boot_event_checked_host.cpp -o /tmp/ase295san && /tmp/ase295san

周期1/2.5/5ms、1〜8 gyro/accel pair、fault位置全組合せ、accel 1g/1.4g/交互、fault 6種（なし、gyro NaN、gyro重複、accel NaN、accel重複、旧epoch gap）。各324条件、計1944条件。
| 指標 | 結果 |
|---|---:|
| 正常・旧epoch gap隔離 | 648/648 両方式成功、逐次referenceと全q成分/時刻/補正回数一致 |
| 注入4種の異常を含む旧replayの成功 | 1296/1296 |
| 厳格replayの異常成功 | 0/1296 |
| 厳格拒否時 | seedの公開状態・補正回数・accel時刻保持 |
| 参照系列のaccel false（全試験累計） | 5364 |
追加境界: seedと同時刻のgyro/accel重複を各1条件棄却、初回accel falseを含む正常な同時刻別ストリームを1条件許可。連番は全条件で連続。物理真値との精度ではなく、同じフィルタの逐次適用との一致。異常条件は設計上の拒否分類であり実機発生率ではない。全state bytesの同一性は未検査。

## 資源
PC sizeof AsyncTilt=104B、BootEventRing<8>=304B（永続増分0B）、追加画像0B、再生O(k)。accelの追加一時値はuint64_t×2とAsyncPoseState（PC論理48B、コンパイラ・stack実測なし）。仮に追加100〜500cycle/eventなら1400event/sで240MHz dual core正規化0.0292〜0.1458%、8event再生の追加時間3.33〜16.67us。実際のsnapshot、有限値チェック、分岐、時計/ロック、キャッシュ、WCETは未測定。旧replayの全回帰とターゲットビルドは今回未実行。既存本番呼出は変更なし。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cd81ceff1937db84e1607d726da357e9bcedd6a8/include/boot_event_ring.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cd81ceff1937db84e1607d726da357e9bcedd6a8/include/async_imu.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cd81ceff1937db84e1607d726da357e9bcedd6a8/include/tilt.hpp
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、2026-12-29 V1BでBMM150省略を再確認。既出のリビジョン注意）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （ホスト時計us、物理sample時計と区別）
外部コード転用なし。Git直接接続はDNS失敗、API利用。試験済みblob: async_imu 7f4a427962420580d31f7eee0b34e1e54e5d8a47、ring 14f9d1d48f79264e4e83e631262e8252a6474c19、test 43bccec1a28d57f121b7e32b855dfadafa898417。

## 次回
実ownerのaccepted cursor/state同一commit、期限拒否（再試行）と入力異常（gap/再初期化）の型付き分類、strict経路での#281/#294回帰、独立欠測世代/旧revision/ACK/permit統合、FIFO実時計/WCET、3D視覚融合/特徴共有。基本方針と本番ファーム変更なし。CI/ESP32ビルド/実機・物理精度は未検証。
