# 032: 共有カメラの利用者間遅延とepoch公開境界
2026-12-22 JST。開始時の進捗末尾031、直前報告コミット3e2d6fa6b0d7044c56f791c3ebb3cbf1546ae554。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、031、019、共有プール・追跡・回転予測・連続履歴・診断コードを確認。031のpush workflow検索は空配列でありCI成否は未確認。

## 問いと原典
単一bankの追跡を共有カメラに接続する際、既存camera taskのclient 0 callbackで実行すると他の利用者が巻き添えになるか。独立consumerの必要性と期限・epochの契約を確認。
- 既存コード（blob SHA）src/camera_diagnostic.cpp b00ba2516c6253e45b8a8f11a93dd884c6952264、include/locked_camera_pool.hpp 4dfb5b693d896e716699e0c2923d27048a320720、include/frame_reference_gate.hpp 606186989bcdb9a9dfa08a744e53c15a0f9fc76e、include/patch_halo_tracker.hpp fcf6bb030e0718c5833b08bc5e4a1efcccff66fc。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/3e2d6fa6b0d7044c56f791c3ebb3cbf1546ae554/src/camera_diagnostic.cpp : 現診断はclient 0,1のreadを順次実行。readはlock外でcallbackを呼ぶが同期的に復帰するため、その間は同じtaskの次回取得・client1が待つ。
- https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz dual-core、8MB PSRAM、GC0308最大30fps（公称）。
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html : pinned task、stack単位B、短いcritical section、blocking禁止。外部コード移植なし。固定esp32-camera原典URLの再取得は失敗したので今回は019のドライバ調査以上の主張をしない。

## 新規ホスト思考実験
tests/camera_consumer_schedule_model.js を実行し75 assertions PASS。合成時刻300回、33333us周期、画像受信時の年齢20ms、他consumer処理2ms、入力期限50ms、maxPair140ms、minPair0/90ms。追跡処理3/15/40/80msを比較。逐次方式は生産者がbusyの源フレーム機会を破棄。独立方式は生産者・各consumerが独立した理想的実行資源を持ち、busy中のconsumerはその機会を捨てる（待ち行列なし）。実際の2coreスケジューラ、DMA、カメラキュー、コピー、PSRAM競合、割込、OS、特徴選択精度はモデル化しない。処理時間は壁時計の仮定でCPU稼働時間ではない。結果は採用可能な時刻ペア数であり、追跡成功率ではない。epochの5通りのリセット境界も検証。
|仮定の追跡時間|逐次 publish/300|独立 publish/300|逐次 他consumer最大年齢|独立 他consumer最大年齢|30Hz観測候補(逐次/独立)|
|---|---:|---:|---:|---:|---:|
|3ms|300|300|25ms|22ms|299/299|
|15ms|300|300|37ms|22ms|299/299|
|40ms|150|300|62ms|22ms|0/0|
|80ms|100|300|102ms|22ms|0/0|
他consumerの50ms以内完了は3/15msでは両方式300、40/80msでは逐次0・独立300。minPair90msの場合は3/15msで99ペアと200skip、40/80msで観測候補0。失敗でbank無効化されるため期限内のseedまで戻れない。受信年齢20msなら残り30ms。独立化だけでは期限超過を救えない。試験ソースコミットdb33cd4171468c7fb6627b3af67376027f2f2588、mainから再取得し完全一致確認。
再現: node tests/camera_consumer_schedule_model.js

## 実接続案（未実装）
1. camera producerはpublishCopyとdriver返却のみを担当。consumerは自分のread callback内でゲートbegin、姿勢ペア取得、予測、SAD1回、新bank capture。skip/重複時は画素処理不要。物理bankとgateの無効化を必ず一致させる。参照bankの上書き前に旧座標を観測用に値コピー。readのboolはlease取得成功のみ、観測成功とは別。
2. read callbackを抜けてleaseを解放する。観測候補は値型で保持。結果公開はContinuousPoseHistory::withCurrent(epoch,fn)内の短い処理で、FrameReferenceGate::publishと値型mailbox copyを一体化。リセット後の消費も同じepoch確認を行う。画像コピー・SAD・log・別lock取得をhistory lock内に入れない。resetがpublish前なら公開拒否、publish後consume前なら消費拒否。時計・sequence再起動はサービス再初期化。
3. 既存CameraPoolは1writer/2clientの各1lease/最新slot除外で4slotなら予約候補が最低1個ある（serial枯渇除く、014の再確認）。新taskは追加画像バッファ不要だがstack/TCB・CPU競合は増える。独立taskはまず比較envとし、同一coreでの優先順位・待ち・共有メモリ競合を実機測定する。既存診断を置換しない。
4. CPU試算: 71936比較×10cycle/240MHz=2.997ms/frame、10/30Hzで片core約3.0/9.0%、全体1.5/4.5%（SADのみ）。新task stackを仮に4096B予約すると内蔵RAM初期予算64KiBの6.25%、TCB等別。実測後に決定。追加stackと隔離効果を比較する。

## 限界と次回
この回はsource監査と抽象モデルのみでC++実接続・独立task・epoch mailbox・特徴品質・実機を未検証。ローカルgitはDNS失敗、GitHub連携で保存。031のCIは未確認。次回は単一bankとleaseのC++接続を小さく分け、まずcallback内の追跡/参照更新とlease解放後の公開候補をホスト実コードで回帰。その後独立consumer比較env、特徴選択と再探索優先度、相対回転推定、CPU余力計測へ。基本方針・ファームウェア本体は変更しない。
