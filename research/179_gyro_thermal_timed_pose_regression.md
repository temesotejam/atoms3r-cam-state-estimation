# 179: 実history / timed snapshot adapterの統合回帰

2026-12-28 JST。開始main e9ab2bf54412129938a1de6bf7a9c3c4de799b61。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、178と実adapterを確認。178で未実行だった実型テンプレートのinstantiationと176回帰を優先。基本方針・本番firmware・CI設定は変更しない。

## 方法と実測（PCのみ）
ローカルgitはDNS解決失敗。GitHub連携で取得した以下の9 headerおよび176 testを手元に転記し、git hash-objectが取得blob SHAと一致することを確認した。
- clone_thermal_quality_latch.hpp 7aee4aa9ae99c42e049f96739a58dd393dc195ba
- clone_thermal_retained_latch.hpp 13e0da49280e6080f0675e53907b6dcaefe0af26
- clone_thermal_retained_pose.hpp 6651953fd2853ea78427577bc476a418491e1ef6
- clone_thermal_retained_slot.hpp 23ad947716cfa3c48af644ca28069ca8852ade6b
- clone_thermal_pose_snapshot.hpp 71f8089b0671bcfaa4e3abdec78628d78dc1896d
- clone_thermal_live_output.hpp ca2f597a69fa4dfaa7cee957b2783dac296f8534
- clone_pose_extrapolation.hpp 5653ecf6a6c15917ae7cfb4e416cba74698ddd00
- tilt.hpp 94f05cf1b9e693500867fb9caddfbe74885fafbd
- clone_thermal_gyro_history.hpp b4b1779d3d470f10a2abe5b8778e3d2edeabd187
- tests/clone_thermal_retained_pose_host.cpp a51e1ca11034e7b3a1beaeaff35b93fbeb2c3e26

上記9 headerと1 testについて、各testを g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude、および -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie でコンパイル・実行。両構成ともPASS。
- 176既存: cases=2400 built=2200 reads=456 predictions=360 retained=168 budgetReject=96 slot=144 snapshot=96 prediction=72。
- 新規 tests/clone_thermal_timed_pose_host.cpp（検証blob a17e4bdb38d862ae80085210538d56699b80753f）: cases=1440 stored=84 invalidated=1356 late=41 clockRejected=25 steps=720 slot=144 snapshot=96 history=784。
- 3標本・2区間の実historyを使い、開始時刻、完了時刻、gyro/thermal期限、温度遅延、gap、異常anchor、2区間目step失敗、stale anchorを直積。外部から注入した時計と独立指数stepで決定論的検証。正常時の姿勢xyzは解析的な200us一定角速度の参照と各成分差1e-7未満、端点補正rateは一致。外挿時刻tagも検査した（外挿角度の新規誤差統計は未測定）。
- 開始時点でbuilder候補が成立し、終了時に期限超過した41条件を全棄却。候補成立後の時計逆行25条件も棄却。完了前のreadは拒否。各条件で同一ticket再試行とadvance後旧ticket再試行（計2880回）の時計/step呼出は全0。失敗後の通常advanceで再有効化しないことも確認。
- 84/1440は異常を意図的に増やした合成条件の比率で、実機の可用率ではない。期限は境界検査用の短い仮定値であり製品設定ではない。時計注入・実headerは実際に動作したが、物理IMU・実時計・本番nominal kernelは未使用。

## 資源と判断
既存実装は無変更。PC sizeof slot 144B、snapshot 96B、history 784B（slot+history=928B、stackや他推定状態を除く）。追加永続RAM、画像バッファ、実行時動的確保は新規回帰のみなので0。実historyは最大15区間でpreflight+replayの2走査、最大30区間訪問、nominal step最大15回（途中失敗を除く）。旧/duplicateの検査O(1)。400Hzで毎回最大15 stepなら6000 step/s、例えば1 step 1000 cyclesという仮定では6M cycles/s=240MHz片core2.5%、2core全体1.25%（走査・時計・OS等を除外）。これは実測cycleではなく負荷の尺度。前回の300 cycles gate仮定は全体0.025%。今回のテストは速度改善自体ではなく178の既存削減機構が実historyでも働くことの確認。角度成分一致を実機精度の保証に用いない。

## 出典
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-28再確認、240MHz dual core）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （us、deep sleep後ゼロ。今回の注入時計とは別）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e9ab2bf54412129938a1de6bf7a9c3c4de799b61/include/clone_thermal_retained_pose.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e9ab2bf54412129938a1de6bf7a9c3c4de799b61/research/178_gyro_thermal_completion_clock_cpp.md

## 次
owner寿命nonceと旧producer隔離を優先。再構築後の同一epoch/revision/generation/sampleUs衝突、再起動時の時計domain、停止ACKとin-flight workを分けて検討する。実nominal kernel、161回帰、168 coalescing、RTOS、ESP32 build、CI、実機は未確認。
