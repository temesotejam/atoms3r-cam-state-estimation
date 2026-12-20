# 010: 初回ESP32ビルド成功とBMI270非同期観測の受理条件
2026-12-21 JST。基準main e693bbb777014ffcbd5597921febd0a18803873a。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、009、src/main.cpp、include/tilt.hpp、platformio.ini、CIを再読。目標・基準実装は変更しない。

## CI実績（GitHub Actionsログ、実機ではない）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50687474743 : host / firmware とも completed/success。
- host: GCC 13.3.0、C++11 -O2 -Wall -Wextra -Werror、roll400=0.366410 roll200=0.362757 yaw90=89.999870 yawDrift=9.999970 falsePitch=-17.456833 sizeofTilt=56 PASS。
- firmware: pio run 成功 54.88秒（ランナーでのビルド時間）。RAM 22,120/327,680 B (6.8%)、Flash 491,781/3,342,336 B (14.7%)。リンク時の診断ファーム全体であり、実行中の空きヒープや推定機能の追加RAMではない。
- framework-arduinoespressif32 3.20016.0、toolchain-xtensa-esp32s3 8.4.0+2021r2-patch5、M5GFX 0.2.22+sha.3944fed、M5Unified 0.2.17+sha.8108bfa。
- 診断成果物 https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50687474743/artifacts/17391460803 (ZIP 6,064,675 B、失効予定 2026-12-28 07:18 JST)。実機への書き込み・起動確認なし。
- hostログにNode.js 20 actionのNode.js 24強制実行の警告。今回成功したが、将来固定actionの更新候補を検討する。今回変更しない。

## マスクの原典監査
- M5Unified 0.2.17 https://github.com/m5stack/M5Unified/blob/0.2.17/src/utility/imu/BMI270_Class.cpp#L121-L153 （ファイルblob 41732382bbdfe413be758748bca24d9a15a3a1d8）
- https://github.com/m5stack/M5Unified/blob/0.2.17/src/utility/IMU_Class.cpp#L400-L460 （blob c57d8e54c6a70273b2c94d52c8941146b4768157）
- https://docs.m5stack.com/ja/arduino/m5unified/imu_class
- タグのcommit APIは8108bfad04a20ff4e57c0751f62dd6f137a6と一致。SHA直指定のファイルAPIは404だったためタグ経由で取得した。
BMI270 getImuRawDataはINT_STATUS_1の上位3ビットを読み、いずれかが立てばAUXから20B読む。0x80=accel、0x40=gyro、0x20=magに従ってそれぞれのraw値とマスクを更新。IMU_Class::updateはマスクを集約しホストmicrosを記録。getImuDataは保持されている全軸を変換するため、マスクなしの成分が新規とは限らない。マスクはFIFOサンプル数でも同時サンプリングの保証でもない。beginに明示的なACC_CONF/GYR_CONFの書き込みは見当たらず、ODRは実機で読み返す。setCalibration(0,0,0)は自動更新強度をゼロにするだけで既存オフセットをゼロ化しない。beginはNVSオフセットを読み、なければ初回値で校正を試みるため二重バイアス補正に注意する。

## 問い: 現診断ファームの同時マスク制約で何が失われるか
src/main.cppではgyro受理かつaccelマスクの時だけaccelを渡す。Tilt::accelもt==tg_を要求する。これは診断用の制限であり、非同期補正の完成形ではない。
仮定: 1msポーリング、gyro 200Hz（5ms周期）、accel 100Hz（10ms周期）、位相0..9ms、通信遅延なし、各新規値が次回読出しまで保持、1秒。位相0/5msでは100/100の加速度マスクが同時、残り8位相では0/100。初回補正の初期化等は含めず、同時マスクの機会のみ数える。位相の実分布は未知、80%の実機欠落率を意味しない。簡易モデルを今回ホストJSで評価、同等のNode再現コードをtests/imu_mask_phase.jsに保存（Node CLIは未実行）。
同時性を強制すると、静止状態でも補正が全く入らずジャイロドリフトが残り得る。逆にマスクのない古い加速度を毎gyroで補正するのも観測鮮度・重みを誤る。

## 次の実装候補（未採用）
gyro/accelを独立した時刻付きイベントとして受ける。gyro最新値で短時間の姿勢予測を行うか、時刻順に処理する小さなバッファを設ける。遅延観測の再伝播は後段。初期比較は補正時刻が最新gyroから0..5ms遅れる条件を明示し、角速度200deg/sなら最大1degの時刻ずれ由来角差（純回転近似）。同時マスク廃止の際も長い欠測、順序逆転、重複、未初期化は棄却・診断。初期姿勢は静止時の重力で初期化しYaw未観測を明示。校正はNVS補正の有無を記録する。
仮定の追加RAM: gyro時刻8B+3軸float12B+有効フラグ等を24Bとした1件、accel時刻付き1件24Bで48B（ABI未確認、履歴なし）。追加計算は400Hz gyro/200Hz accelで毎accelに1回予測・補正が必要と仮定し、各20us CPU activeなら追加予測分は4ms core-time/s = 2コア全体0.2%。実機の時間、精度、RAMは未測定。
次: 非同期時刻受理と静止初期化のC++テストを追加し、真のサンプル時刻とホスト読取時刻を分離する。既存基準を残す。
