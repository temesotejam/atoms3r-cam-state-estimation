# 調査進捗

- [001 ハードウェア原典確認・画像取得予算](001_hardware_camera_budget.md): 公式仕様確認、画像帯域と同期誤差の理論計算。実機未検証。

- [002 GC0308ネイティブ輝度出力と共有カメラ設計](002_gc0308_native_grayscale.md): 固定コミットのソース監査、Y8対応、DMA経路、視野・時刻・帯域の比較。実機未検証。

- [003 BMI270のODR・FIFO・共通時計](003_bmi270_odr_fifo_timing.md): 公式仕様・固定M5Unifiedソース、400kHz I2C占有率、非対称ODR、タイムスタンプ復元。実機未検証。

- [004 計測環境と期限超過](004_benchmark_environment_and_deadlines.md): Arduino設定監査、CPU余力/期限測定設計、ホスト思考実験4ケース通過。実機・ビルド未検証。

次回: ESP32-S3 SIMDのSAD・INT8演算、続いてarduino-nano-lm原典監査。並行課題: 実際のArduinoバンドルカメラ版・M5Unified/M5GFX依存固定、計測ファームウェア実装とビルド。基本方針は変更しない。
