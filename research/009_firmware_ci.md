# 009: ホスト回帰とESP32-S3ビルドを分離したCI基盤
2026-12-21 JST。基準main 536e1020d6ee5b16e6ef2d9db0a57a3a8d1a8a31。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、008、platformio.ini、src/main.cpp、include/tilt.hpp、tests/tilt_host.cpp を再読。方針と目標値は変更しない。

## 問い
前回はPC上のC++回帰に成功したがESP32向けコンパイラを取得できなかった。ホスト成功とターゲット成功を混同せず、以降の変更で両者を独立に再検証できるか。今回の環境にも pio と xtensa-esp32s3-elf-g++ は見つからなかったため、GitHub Actionsの標準Linuxランナーに診断ビルドを委ねる設計を追加する。実機書き込みや実機計測は行わない。

## 原典
- PlatformIO公式CI https://docs.piolabs.com/guides/ci/github-actions （既存projectはpio runを使う）
- PlatformIO Core 6.1.18 (2025-03-11): https://github.com/platformio/platformio-core/releases/tag/v6.1.18
- GitHub Python workflow https://docs.github.com/en/actions/tutorials/build-and-test-code/python
- 固定actions: https://github.com/actions/checkout/tree/11bd71901bbe5b1630ceea73d27597364c9af683 (v4.2.2), https://github.com/actions/setup-python/tree/a26af69be951a213d495a4c3e4e4022e16d87065 (v5.6.0), https://github.com/actions/upload-artifact/tree/ea165f8d65b6e75b540449e92b4886f43607fa02 (v4.6.2)。タグからSHAを取得し固定した。

## 設計と判断
.github/workflows/firmware-ci.yml: host jobは既存C++11のassertを有効にして厳格警告付きでコンパイル・実行。firmware jobはUbuntu 24.04/Python 3.11/PIO Core 6.1.18、既存platformio.iniでターゲットコンパイル。依存一覧・pip freeze・サイズをログに残す。両jobは独立のためホスト回帰の成否とターゲットビルドの成否を個別に追える。成功時のみ診断用バイナリ・ELF等を7日間保存する。アップロードや実機実行はしない。pushはコード・テスト・環境定義変更に限定し、調査文書だけの更新では無駄に起動しない。PRと手動起動も可能。読み取り権限のみ、checkout資格情報の永続化なし、キャッシュなし、各jobのタイムアウト5/20分。現段階では依存ダウンロード失敗が見えることを速度より優先する。
ランナーイメージ、Pythonパッチ版、pipの間接依存、PIOの間接パッケージは完全固定でないため、ビット単位で再現可能とは主張しない。既存M5GFX/M5UnifiedのSHA固定を維持し、解決された版をログから監査する。

## 資源の評価ゲート
| 段階 | 確認できること | 確認できないこと |
|---|---|---|
| ホスト回帰 | 数値・境界条件 | MCU時間、ABI |
| ESP32ビルド | API互換、リンク、静的Flash/RAMサイズ | 実際のヒープ、周期、精度、カメラ共存 |
| 実機単独 | コア別負荷、取得周期、鮮度、RAM、真値誤差 | 他用途併用時の余力 |
| 実機併用 | 追加処理の期限達成率、CPU/帯域競合 | 未試験環境への一般化 |

定量予算の例（理論値、変更なし）: 2コア240MHz合計の10%は48M cycle/s。400Hz gyroと200Hz accelが各20us CPU activeなら12ms core-time/s = 全体0.6%。実際はドライバ、割込、待機、ログの費用を別測定する必要がある。リンク時RAMサイズと64KiB以下の推定追加内蔵RAM目標は同じ指標ではない。CI導入自体の実機CPU/RAM増加はなし（ファームウェアソースは変更しない）。

## 検証状態
CI定義のコミット時点ではターゲットビルド結果未確認。実機未接続。Actionsが起動しなければ権限・設定・イベントを確認し、手動実行を検討する。CIジョブの完了状態とログに基づいて次回以降結果を記録する。最初の成功後も実機用の推定器・診断を完成としない。次: CI結果・依存実版確認、BMI270 updateマスク/ODR監査、初期姿勢/校正/非同期加速度の設計。
