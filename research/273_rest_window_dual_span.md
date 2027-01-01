# 273 静止初期化の両ストリーム実観測spanとC++11接続
2027-01-01 JST / 合成ホスト時刻・実C++コード / 採用保留

## 問い・監査
開始main 14716fdbde8702b074f1f3998b7c954f590308f2。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、#012/#272と実ソースを確認。include/rest_window.hpp (blob 4b753e736775a9f7a0471b32ede24cd6fe8d5fb5) のready条件は gyro eventの時刻 t に対し t-firstG >=2s と t-firstA >=2s。後者は実accel最終時刻 lastA を使わず、最後のaccel観測が途絶えても40ms以内ならreadyに達する。#272の両ストリーム実spanを要求する契約とは区別する必要がある。これは従来診断の物理静止保証を否定するものではない。ギャップ検査と観測spanは別条件。
候補: feedCovered() を追加し、共通実装で lastA-firstA>=2s を追加要求。gyroはready時のgyro eventなので既存条件でspanを満たす。満たさない場合はcollecting継続（既存期限/ギャップ/品質制約は維持）。feed() は従来条件のまま。src/main.cpp は変更しない。#272の外部許可、取消、epoch、完了時刻検査はまだ統合していない。

## 実行
実include/tilt.hpp (94f05cf1b9e693500867fb9caddfbe74885fafbd)、async_imu.hpp (fcfe9b533db9d7fbc9d77a13a8fe2d115720353d)、rest_window.hpp を取得。コンテナからGitHub直接git接続はDNS失敗のため、接続済みGitHub APIの原文をローカルに再現しgit hash-objectで3原典blob一致を確認。候補header 6b3fb753d8831446872c053afe5747c9cdb7e0f6、テスト 901197c999b1993f4db7c7c7053ebc38957cc7f5 を実コンパイル・実行。g++ Debian 14.2.0、C++11 -O2 -Wall -Wextra -Werror および -O1 -fsanitize=address,undefined。両者出力一致、assert PASS、sanitizer診断なし。

tests/rest_window_coverage_host.cpp: gyro 200Hz、accel周期10/17/20ms、各周期内の整数ms位相全列、2000msから0/10/20/30/40ms欠測、1ms poll、静止相当の一定ベクトル（30deg傾斜、gyro bias 0.5deg/s）。235条件の均等列挙であり現実の発生率ではない。
|評価|従来 feed|候補 feedCovered|
|---|---:|---:|
|ready|235|162|
|accel実spanが2s未満のready|195|0|
|非ready|0|73|

従来ready時の最大span不足28ms、双方ready時の最大追加待ち30ms。候補の全162 readyでbias誤差<1e-7rad/s、重力方向成分誤差<1e-6、実AsyncTilt reset+gyro+snapshot成功、20ms超の鮮度切れ確認。一定データの構造試験であり、雑音・動的外乱下の精度改善は未評価。候補の非ready増加は欠測に対する可用性低下。静止物理保証は依然別で、サンプル端点spanだけでは連続静止を証明できない。

## 資源・出典
PC sizeof(RestWindow)=88B、AsyncTilt=104B（#012と同値）、追加状態・画像バッファ・履歴0B。候補の追加判定は既存時刻の64bit差分/比較と分岐。仮に全1000 poll/sで各20 cyclesなら20,000 cycles/s / (2*240MHz) =0.00417%（全2コア、校正中のみの概算、実機計測ではない）。実際はready候補条件成立後だけ。現行feed利用時に性能が全く変わらないことやコンパイラのインライン化は未計測。
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz dual core、BMI270、カメラ最大30fps、現物リビジョン未確認。
- ESP-IDF 4.4 https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html : 起動基準us、deep sleep復帰時ゼロ。host read時刻とセンサ取得時刻を同一視しない。
- 原典コード固定: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/14716fdbde8702b074f1f3998b7c954f590308f2/include/rest_window.hpp
- 候補header commit 206a2a6fb8a46422efe96a98ec3c7c66018f1bec、試験commit d25c0f9a6abee8a694ca90bd87910607fdf7f526。

次回: #272の許可契約とfeedCovered接続、実際の適用時刻と取消/epoch/seqの競合、初期化出所と現在品質の分離。実機・ESP32ビルド/CI・実センサ時刻・3D推定・1kHz連続運用・実画像未検証。基本方針、既存feedの判定、mainの動作は変更しない。
