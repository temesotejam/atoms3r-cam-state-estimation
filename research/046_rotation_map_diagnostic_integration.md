# 046: 共有画像解放後のMAP診断接続
2026-12-22 JST。開始main 587db9ee94e9ca06c9261c7302997996259f5d83。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、045、consumer、回転射影、履歴、CI、既存統合テストを確認。基本方針を変更しない。045 CIはrun 51055220148、全12 job successをGitHubで確認。

## 問い
未丸めIMU予測と実追跡中心を接続し、画像/履歴ロックの外で全点MAPを実行できるか。単独の比較env imu-camera-y8-rotation-map を追加。既存のenvを残すが共通consumerのMatchにfloat 2個を追加するため、旧envにも小さなコピー/stack増加がある。予測射影は再計算せずpatch()のオプション出力から取得する。画像中心はtop-left+3.5。publish callbackは固定値コピーのみ、poll復帰後にMAP入力を生成して推定。推定後に共通時計と履歴epochで候補を再確認。50ms ageは既存ゲートから引き継ぐ仮値で露光時刻は未校正。履歴ロック取得前の時刻サンプルなので厳密な原子的期限保証ではない。結果はタスク内の歴史的診断サンプルのみ、融合やライブ姿勢公開はしない。ログは1秒集計と最後の採用候補（時刻、epoch、回転残差rad、共分散上三角rad^2、cost）。事後共分散を独立視覚観測として再融合しない。

## 資源と検証
追加の未丸め予測配列128B、Matchは一般的な4B alignmentなら10Bから20Bとなり16点で160B増（ABI未測定）、コピーObservation約360B、入力304B・出力88Bは045のホストsizeof。これらは論理/個別サイズで合計stack上限ではない。追加画像バッファ0B。MAPの主要1211積和、3万cycle仮定で片コア0.125ms、10Hzの2コア全体0.0625%。SADなども含む実際のCPU負荷は未測定。map_diagのwall timeはプリエンプション込みでCPU runtimeではない。map sampleのログ負荷も実測する必要がある。
既存の実consumerホスト回帰に16点の+1px並進、未丸め予測、MAP回転ゼロ、期限・epoch境界、非単位回転の射影出力照合を追加。ローカルgitはDNS失敗、今回新規コードのホスト/ESP32 CI結果は未確認。CIに新envを追加した。実機検証、校正、ロバスト版、CPU余力probeは未実施。

## 資料
M5Stack公式 https://docs.m5stack.com/ja/core/AtomS3R-CAM （2026-12-22確認、240MHz dual core、最大30fpsは公称）。既存コードの基準コミット 587db9ee94e9ca06c9261c7302997996259f5d83。MAP数値計算の資料は045参照。

## 次回
新CIを確認して修正、041の有界ロバストMAPのC++移植、実機診断ログの取得、全SAD候補の計測（棄却時含む）、別タスク余力probe。融合は事前二重利用と時刻/外部校正の解決後。
