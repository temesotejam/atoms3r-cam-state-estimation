# 003: BMI270の実効サンプル周期、I2C予算、FIFOと共通時計
調査日 2026-12-21 JST / Phase 0
基準 main: 440b746a4050ff14b302b209e47ffd82a31017ff
README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、001、002確認済み。実機未接続。基本方針変更なし。

## 問いと結論
1kHzでループを回すことと、1kHzの新しい6軸観測を受け取ることは別である。姿勢出力周期、ジャイロ予測周期、加速度/磁気補正周期、FIFO読出し周期を独立させる。初期は200Hzの実測を優先し、400Hzジャイロ＋200Hz加速度を追加比較する。1kHz相当の出力を目指すなら観測の鮮度を表示し、予測値を新規観測扱いしない。

## 原典・ソース監査
- Bosch BMI270 Datasheet BST-BMI270-DS000-08 rev1.6 (2026年3月), pp.32,34–39,100–106: https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.pdf
- Bosch製品仕様: https://www.bosch-sensortec.com/en/products/motion-sensors/imus/bmi270
- Espressif ESP-IDF v5.4.5 ESP32-S3 I2C: https://docs.espressif.com/projects/esp-idf/en/v5.4.5/esp32s3/api-reference/peripherals/i2c.html (master 400kHz以下を指定。BMI270側の高速モード対応だけでは高速化できない)
- M5Stack公式ボード: https://docs.m5stack.com/ja/core/AtomS3R-CAM (I2C 0x68、BMM150はAUX)
- M5Unified固定コミット 4a1c5343330f7d54cfab38302ebf98dc9ef6de0f の下記3ファイルを取得。採用版をこの版と確定したわけではない。
  - https://github.com/m5stack/M5Unified/blob/4a1c5343330f7d54cfab38302ebf98dc9ef6de0f/src/utility/imu/BMI270_Class.cpp
  - https://github.com/m5stack/M5Unified/blob/4a1c5343330f7d54cfab38302ebf98dc9ef6de0f/src/utility/imu/BMI270_Class.hpp
  - https://github.com/m5stack/M5Unified/blob/4a1c5343330f7d54cfab38302ebf98dc9ef6de0f/src/utility/IMU_Class.cpp

ACC_CONF(0x40), GYR_CONF(0x42) 下位4bitのODRは100/200/400/800/1600Hzが共通 (0x8/9/A/B/C)。ジャイロの通常データレジスタは3200Hz(0xD)まで。公称6.4kHzはOIS/プリフィルタ経路を区別する。1kHzのODR設定はない。加速度・ジャイロのリセットODRはそれぞれ100/200Hz (0xA8/0xA9)。M5Unified調査版のBMI270_Class::beginはODRを明示設定していないため、初期化後の実レジスタ値を確認する必要がある。1000Hzでupdateしても新しい加速度/ジャイロが1000回ずつ得られるとはいえない。
同版 getImuRawData はINT_STATUS_1(0x1D)を1B読み、上位3bitのいずれかが立てばAUX_X_LSB(0x04)から20B一括読出し。センサごとの更新フラグに応じ値を更新し、FIFOやSENSORTIMEは読まない。IMU_Class::updateは先頭IMUの読出し後に_latest_microsを設定（新規データがない場合にも時刻更新する構造）。観測時刻ではない。BMM150の設定コメントは30Hz、BMI270 AUX_CONFのリセットODRは25Hzなので磁気の実際の新規サンプル率は別途確認する。AUXの更新をジャイロ更新に数えない。レンジ設定変更時は変換係数も整合させる。
追加監査事項: _upload_fileが失敗経路でもtrueを返す実装、INTERNAL_STATUSの判定結果が戻り値specに反映されない箇所がある。採用版で再確認し、初期化成功はCHIP_ID、INTERNAL_STATUS、設定readbackを別途検証する。既存ライブラリを無条件に変更しない。

## I2C占有率の理論比較
400kHz、7bitアドレス、レジスタアドレス1B、repeated STARTでN byte read。各アドレス/データはACK/NACK含む9 SCL clocks。1 readは9*(3+N) clocks (START/STOP、バス待ち、ドライバ、伸長を除外)。
- M5方式: status 1B + data 20B =243 clocks=607.5us (毎回新規フラグがあると仮定)
- 直接6軸+時刻: 0x0Cから15B (加速度6+ジャイロ6+時刻3) =162 clocks=405us。鮮度確認が別のstatus 1B readなら合計198 clocks=495us。センサ時刻は現在カウンタであり観測時刻そのものではない。
- FIFO方式: header付き、同一ODRの6軸13B/組、N組/読出し。FIFO_LENGTH 2B read (5B相当)、FIFO_DATA readのアドレス等3B、末尾sensortime 4Bを含むモデル。9*(13N+12) clocks。実際には長さ変化、末尾時刻未取得、オーバーリード、部分フレーム、設定フレーム、再読出しを考慮。

| 周期 | M5方式 % (毎回更新) | 直接15B+status % | FIFO N=1 % | FIFO N=2 % | FIFO N=4 % |
|---:|---:|---:|---:|---:|---:|
| 200Hz | 12.15 | 9.90 | 11.25 | 8.55 | 7.20 |
| 400Hz | 24.30 | 19.80 | 22.50 | 17.10 | 14.40 |
| 800Hz | 48.60 | 39.60 | 45.00 | 34.20 | 28.80 |
| 1000回/s (仮想比較、ODRではない) | 60.75 | 49.50 | 56.25 | 42.75 | 36.00 |

FIFO N=4は1回1.44msのバス占有。400Hzでは最古サンプルのバッチ待ち7.5ms、全読出し完了まで概算8.94ms。200Hzでは16.44ms、800Hzでは5.19ms。N=2は0.855msのバス占有、400Hzで最古3.355ms。N=1は0.5625ms。このモデルは満杯を待たない定期読出し、割込みジッタ、センサ内部フィルタ群遅延を含まない。I2Cの占有率をCPU使用率と同一視しない。同期I2C待機、OS、割込み、ロックの実時間/CPU時間を別々に測る。
FIFOの標準2048Bは13B/組なら理想上限157組 (実際は予約・フレーム等で減る)。400Hzで約0.39秒、800Hzで約0.196秒。これは一時的な遅延耐性であって許容観測遅延ではない。欠落/overflowを検知したら積分品質を下げ、欠損区間を新しい観測で埋めた扱いにしない。

## 非対称ODRの思考実験
FIFO header modeでは異なるODRのセンサを共通の時刻グリッドで扱える（定常状態）。加速度200Hz、ジャイロ400Hzなら5msに6軸13B+ジャイロ単独7B=20B、4000B/s。双方400Hzの5200B/s比23.1%減。N=2相当の読出しでは20+12B相当=720us/5ms=14.4%バス占有 (双方400Hzは17.1%)。ジャイロ800Hz＋加速度200Hzなら5msに13+3*7=34B、6800B/s、同様に1.035ms/5ms=20.7%。AUXはこの比較に含めていない。25Hzで8B追加なら定常整列時200B/sを加算できるが新規磁気観測かどうかはBMM150側も確認。実際のFIFOフレーム組合せはデータで検証する。
候補: A=200/200Hz基準、B=400/200Hz（gyro/acc）、C=800/200Hz。姿勢フィルタはジャイロ全サンプルを積分し、加速度補正は新規時のみ、連続出力には最新状態から必要に応じ短時間予測。Bを第一追加比較とする。磁気を高周期で重複処理する必要はない。低頻度補正の重みは実時間に合わせる（固定ステップgainを流用しない）。

## 共通時計の設計案
BMI270の24bitカウンタは1tick=39.0625us、2^24 ticks=655.36s (10分55.36秒)で周回。200/400/800/1600Hzはそれぞれ128/64/32/16 ticks周期。FIFO末尾sensortimeは最後のフレームの最後のbyteをホストが読み出した時点のカウンタで、サンプル生成時刻ではない。FIFOが空になるまで読んだ場合だけ得られる。設定フレームの次フレーム時刻、ODRグリッド、フレーム種別、欠落を使い復元し、起動時や設定変更直後の不完全なフレームを扱う。
- ホストのesp_timer_get_time()に統一。読出し前後を記録し、短いsensor-time readの時刻を区間で拘束する（中点近似の不確かさは区間半幅以上の誤差を含み得るため実測）。
- カウンタ差は(u_new-u_old)&0xFFFFFF。前進時間が周回未満と確認できる場合に累積し、異常ジャンプ/リセット/長時間ギャップは時計対応を再初期化する。通常の回帰では64bit拡張時刻を使用。
- t_host_us = a*tick_unwrapped+b を短い読出しの複数アンカーからロバスト推定。aの公称39.0625だけに固定しない。クロック相対誤差100ppmという仮定でも60秒で6msずれる。アンカーのジッタと残差を記録し、再同期。
- カメラは002で確認したDMA開始関連の時刻を別途露光時刻へ校正。IMUフィルタ群遅延、露光/行位置の遅延は時計変換とは別に扱う。相対回転の積分は共通時計で画像間隔を切り出す。最新到着時刻で画像補正を直接適用しない。
- 32B/サンプルのホストリング (拡張時刻、raw6軸、flags等、実構造体sizeof要確認) を仮定すると、400Hz×0.25s=100件=3200B、800Hz×0.25s=200件=6400B。256件固定なら8KiBで400Hz 640ms、800Hz 320ms。履歴長はカメラ遅延p99＋余裕から決定。画像メモリを含まない。

## 次の実装計測項目
- 採用版M5Unifiedとesp32-cameraを固定し、IMU設定readback、CHIP_ID、INTERNAL_STATUS、ODR/新規フラグ、INT1の実配線・利用可否を確認する。ポーリングを基準にし、割込みとFIFOを同じ条件で比較。
- 計測用ファームウェアでsample sequence, sensor tick, host read start/end, valid mask, overflow, age, queue depth, CPU active timeとwall timeを記録。同期時計の回帰残差、フィルタ群遅延、1kHz模擬タスクのp99/最大期限超過を測る。
- FIFO初期はN=1/2、N=4は画像補正用履歴/遅延許容条件で比較。FIFOの読み出し競合を避ける単一所有者方式。固定上限と欠落時の再同期を設計する。
- 次回はESP32-S3の計測用ファームウェアの環境固定（PlatformIO/ESP-IDF・M5Unified・カメラの版の整合）とCPU/メモリ計測APIの監査。続いてSIMD・arduino-nano-lm原典へ。
実機、ビルド、精度、負荷は未測定。数値は上記の仮定での理論計算であり、仕様変更ではない。
