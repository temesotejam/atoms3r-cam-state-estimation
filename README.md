# AtomS3R-CAM State Estimation

AtomS3R-CAM単体で、他のアプリケーションに十分な計算資源を残しながら姿勢推定を実現する。可能であれば自己位置推定まで発展させる。

## 最重要方針
- 姿勢推定が直近の主目標、位置推定は発展目標。
- 精度・更新周期・遅延と同時に、CPU、内蔵RAM、PSRAM、カメラ利用機会の余力を評価する。
- 従来の幾何学・信号処理・状態推定と小型NNを公平に比較する。Transformerの採用自体は目的ではない。
- 推論・状態推定は実機単体で行う。PCは学習、開発、評価に使用できる。
- 他のプログラムから再利用可能なモジュールとして設計する。

## 開発資料
- [基本方針・要求仕様・ロードマップ](docs/PROJECT_POLICY.md)
- [小型Transformerの調査背景と応用方針](docs/TINY_NN.md)
- [開発者・AIエージェント向け指針](AGENTS.md)

## 現状
2026-12-21: IMU姿勢推定・カメラ単独診断・PSRAM共有プールのホスト回帰とESP32-S3ビルドに成功。カメラとIMUの独立タスク診断を追加（新規CI結果待ち）。実機ベンチマーク、画像運動推定、視覚慣性融合、学習済みモデルは未実施。数値目標は暫定値であり実測ではない。詳細は[調査進捗](research/README.md)を参照。

## 参考資料
- [M5Stack AtomS3R-CAM](https://docs.m5stack.com/en/core/AtomS3R-CAM)
- [arduino-nano-lm](https://github.com/nejdetkadir/arduino-nano-lm)
- [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/)
