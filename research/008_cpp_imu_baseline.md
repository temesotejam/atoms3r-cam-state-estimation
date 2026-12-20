# 008: IMU基準モデルのC++移植と初期計測ファームウェア
2026-12-21 JST。基準main ae91d940089f29e820aa1292cd5a3890d4893c5e。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、007、既存JSテストを再読。方針・要求値変更なし。

## 問いと成果
007の比例型相補フィルタを、動的確保のないfloat C++11で再現できるか。include/tilt.hpp と tests/tilt_host.cpp を新設。ホストの実際のg++で以下を実行した（ESP32実行ではない）。
    g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/tilt_host.cpp -o /tmp/tilt_host && /tmp/tilt_host
結果: roll400=0.366410 roll200=0.362757 yaw90=89.999870 yawDrift=9.999970 falsePitch=-17.456833 sizeofTilt=56 PASS
| 比較 | 007 JS | C++ float実行 |
|---|---:|---:|
| 400/400Hz 2秒後roll | 0.36641 | 0.366410 |
| 400/200Hz 2秒後roll | 0.36276 | 0.362757 |
| 90deg/s yaw 1秒 | 89.999884 | 89.999870 |
| 1deg/s bias 10秒 | 10.000000 | 9.999970 |
| ノルム1gの偽傾斜 | -17.45684 | -17.456833 |
固定bias補正、400/800回の補正数、ノルム棄却、重複/旧時刻、20ms超欠測ラッチ、未取得/期限切れ/未来時刻のfresh拒否、異常初期値とNaN、単位qもassert通過。現状は既知初期姿勢と固定biasの比例のみ、完全Mahony PIではない。180度反転初期値の収束、任意遅延加速度、カメラ/磁気/位置、動的真値比較は未対応。freshはジャイロ時刻の鮮度だけで姿勢精度や絶対yawを保証しない。

## 依存固定の候補（ソース確認、ビルド未確認）
M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM のPlatformIO例はespressif32 6.7.0、esp32-s3-devkitc-1、qio_opi。今回のplatformio.iniはこれを基礎に8MB Flash、USB CDC、PSRAMを指定した候補。デバッグ大量出力は有効にしない。
- M5Unified 0.2.17: https://github.com/m5stack/M5Unified/tree/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6
- M5GFX 0.2.22: https://github.com/m5stack/M5GFX/tree/3944fedcaa7999b3c8943dfce972d804cb6dacc5
- 固定M5Unified library.jsonのM5GFX依存は>=0.2.22。固定src/utility/IMU_Class.hppとBasic/Imu例からupdateマスク、getImuData、setCalibration、isEnabledを確認。双方のGit SHAを指定したがPlatformIO依存解決結果・Arduino 2系との互換性は未確認。完全なツールチェーンロックではない。
- 原典: https://doi.org/10.1109/TAC.2008.923738 （007と同じ）。本コードは007を移植した独自の比例型基準。

## 初期計測ファームウェア（未ビルド・実機未接続）
src/main.cpp は単一ループのIMU所有者、updateマスクを計数、読出し前後のesp_timer_get_timeの中点を便宜上のホスト時刻とし、gyro/accel同時取得マスクのときだけ加速度補正を試す。別時刻の加速度は棄却しunpaired_aへ。マスクがセンサ固有の新規サンプルを意味する保証はまだない。ODRは変更しない。初期q単位、biasゼロ、校正自動更新なし、軸/符号は実機確認前の仮定。出力はq_candidateと明示し制御に使わない。毎秒、実際のログ区間、poll/mask/受理回数、最大読出し/フィルタ経過時間、内部RAM/PSRAM空きを出す。経過時間はCPU active timeではない。シリアル出力・delay(1)の影響がある。20msを超えるジャイロギャップは再起動まで無効。カメラ・無線・別タスクは未実装。回帰コードと診断ファームを分離し、ホスト検証で実機動作を主張しない。

## 資源と次の検証
ホストsizeof(Tilt)=56B（paddingとflags込み）、ESP32 ABIは未測定。フィルタの永続状態以外にスタック、センサドライバ、FreeRTOS等の費用がある。400/200Hz時、正規化の平方根は最大600回/s、加速度ノルムは追加最大200回/s、合計最大800回/s。400/400Hzは1200回/sで33.3%削減（全観測受理、初期アンカー除外）。加速度ゲートは二乗ノルムを使い棄却時は平方根を省略。処理時間が仮に各20usなら2コア合計0.6%（007の予算、実測でない）。CPU実測値はなし。
ホストにはpioがなく、pip install platformio==6.1.18 は利用可能な配布版なしで失敗。ESP32ビルドは未実行。次回: ビルドできる環境/依存版の検証（CIも候補）、BMI270 ODRとマスクの実装監査、初期姿勢・校正・時刻鮮度の設計、非同期加速度の時刻補正。基本方針維持。実機接続まで精度/CPU/周期を保証しない。
