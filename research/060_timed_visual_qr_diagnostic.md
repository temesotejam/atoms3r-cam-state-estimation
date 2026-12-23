# 060: 時刻付き視覚QRの比較診断接続
2026-12-23 JST。開始main 4cb72d5fffbed608e7726650f57a3c0f0170b142。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、059、既存MAP/robust/patch consumer/CIを確認。059のCI変更commit 290c462760da6a1d6c493f55c6bcee6def8d1806 のpush run 51227095577 は success。実機未接続。

## 問い・原典
既存の追跡結果からIMU事前を加えず、時刻とepochを保持する視覚線形行を得られるか。
- https://docs.openvins.com/update-null.html
- https://docs.openvins.com/update-compress.html
- https://docs.m5stack.com/ja/core/AtomS3R-CAM
上流固定commit未取得、コード移植なし。MAPの既存行生成（回転先頭）を再利用し並進先頭に並べ替え、sqrt(12)で残差と全列を白色化。画素分散1/12は仮定。探索中心と線形化はIMU依存、選択バイアス/誤対応/共通奥行き仮定を除去したわけではない。

## 設計
全点を使用し、既存の10点/60px横/40px縦/3象限/140msペア条件を引き継ぐ。QRの並進退化と回転rankを独立に返す。ロバストMAPのmask、事前、事後共分散、cost gateは使用しない。新規診断env imu-camera-y8-visual-qr は既存全点MAP環境を継承、QRも実行し時間を個別記録。画像lease/history lock解除後の値コピーで演算し、結果候補はepoch再確認、処理終了サンプルから50ms鮮度判定。ログはhistorical、現姿勢として公開しない。期限判定はサンプル時刻基準で厳密リアルタイム保証ではない。rank別/棄却/期限/壁時計・最大3行の記録。既存環境と推定出力を維持。
合成C++回帰コードは100並進条件で既知回転残差の再現、6棄却条件、時刻境界とepochを検査する。今runではローカルgit DNS失敗、C++実行/ESP32ビルド未確認。CIへ追加し、結果が出るまでPASSとは扱わない。

## 資源・精度
scratch 896B（059ホストsizeof）、結果行48B＋メタデータ（新構造体のABIは未実測）。追加画像0B、既存patch stack予約8192Bのまま（余裕未測定）。最大32行の白色化224乗算、QR最大171 Givens/主要行更新2464乗算（059理論上界）等。仮にQR+adapter 100,000cycleなら240MHz片コア0.417ms、10Hzで2コア合計0.208%、30Hzで0.625%。MAPと並行ではなく同一task内の逐次比較なので、MAP単独に対する追加負荷。実時間・PSRAM競合・精度未測定。候補は統計的に独立・校正済みの観測ではない。残差tail/外れ値ゲート未実装、姿勢融合には使用禁止。

## 次回
新CIのhost/ESP32結果確認、clone相対回転観測ヤコビアンと前後相関、弱観測・モデル誤差ゲートの設計、ログから処理時間・stack余裕評価。基本方針変更なし。
