# 272 静止初期化の区間付き一回消費許可契約
2027-01-01 JST / V8 合成イベント列 / 採用保留

## 問いと実装監査
開始main b9182d10cebcd260746a413b8e97cc58f6796174。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、#012/#026/#271と既存ソースを確認。
- include/rest_window.hpp (blob 4b753e736775a9f7a0471b32ede24cd6fe8d5fb5): start(t) は集計を初期化。2秒以上のgyro/accel区間、3秒の期限、間隔・ノルム・分散検査を持つ。物理静止は呼び出し元の前提。
- src/main.cpp (blob 7c145d7859668429d49cc7153044ec521d49e93b): commands()のcは受信時刻でrest.start、再度cで再開始。b/faultでモード変更。readyでAsyncTilt reset/gyro。シリアル1文字には発行元の時刻・seq・epochなし。現行の対面診断操作を否定するものではないが、非同期外部許可への流用は不可。
- include/async_imu.hpp (blob fcfe9b533db9d7fbc9d77a13a8fe2d115720353d): freshは実gyro時刻と内部計算の鮮度で、物理静止や精度の保証ではない。
今回は既存処理を変更せず、外部許可のプロトコルのみをホストモデルで検証。起動時の明示操作を維持。

## 候補契約
信頼された外部発行元が同一時計で {epoch, seq, lo, hi} を発行。loは発行時刻兼保証開始、hiは保証終了。将来区間の保証は外部の物理的コミットメントであり予測による静止証明ではない。受信はloから100ms以内、現時刻から最低2秒の保証残存。100msは比較用仮定。accepted startでseqを消費し、失敗・取消でも再利用しない。active中の重複/新規開始を拒否し、明示取消後の新規seqのみ許可。resetで旧epochの許可・未完了を無効化。epochは時計セッションとモード世代を一意に表すものとし再利用しない。再起動をまたぐ識別方法は未設計。
finishでは観測全区間が開始以後、2秒以上、取得及び適用が開始から3秒以内かつ保証終了以前、RestWindow品質検査PASS、取消なしを要求。境界は包含。判定・状態変更は単一owner上で直列化し、実装ではAsyncTilt resetとgyroの成功後に出所フラグを原子的に公開する必要がある。モデルのreadyはこの全品質結果の代理で、センサデータは生成しない。実際のRestWindowは両ストリームの時刻確認を個別に行うためモデルのfirst/lastだけで置き換えない。認証、時計変換、リセット時の識別子衝突、発行元の取消到着遅延、真の静止保証は別課題。

## 実行結果
tests/gyro_boot_permit_contract.js をV8上で2回実行しJSON一致。Node CLI/CI未実行。全103680条件（均等直積、確率分布ではない）、311070 assertions、うち個別replay等30 checks PASS。
|項目|受信時刻のみ代理|区間/seq/epoch候補|
|---|---:|---:|
|初期化許可|21600|224|
|契約外許可|21376|0|
|物理的偽保証時の許可|10800|112|
|契約内の条件数|224|224|

受信時刻のみの比較器は同じ区間長/品質を要求するが外部seq/epoch/取消/期限を無視する仮想代理であり、現行main.cppの精密再現ではない。候補は独立論理式と全件一致。physicalは品質とは独立にtrue/falseを均等に設定した負例: 契約が成立しても偽保証は排除できない。誤差RMSEや現実の事故率はこの試験から推定不可。#271の等ノルム5deg外乱反例は引き続き成立する。

## 資源と精度
候補C++レイアウト例: uint64_t epoch,lastSeq,startUs,endUs (32B) + activeフラグとアラインメントで40B程度。既存RestWindowのPC88Bに対する独立追加案、実機ABI未測定。画像バッファ0B、サンプル履歴0B。begin/finish/cancelだけO(1)で、通常姿勢予測には追加なし。仮に開始/終了/取消合計10回/s、各100比較等、各10 cyclesなら10000 cycles/s / 480MHz = 0.00208% 全2コア時間（単純モデル、通信/認証/ロック除外）。不正許可抑制と可用性の交換。正常な保証でも残り時間不足で拒否する。精度の改善は未検証。現行の人間による物理確認と低負荷な集計を維持し、無条件自動復帰は追加しない。

## 一次資料
- https://docs.openvins.com/classov__init_1_1StaticInitializer.html : 定加速度下で静止初期化の前提が破綻。ソース https://github.com/rpng/open_vins/blob/master/ov_init/src/static/StaticInitializer.cpp (外部commit未固定、コード転用なし)。
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html : ESP Timerは起動基準の時刻、deep sleep復帰で再起動。別世代間で時刻だけを比較しない。
- https://docs.m5stack.com/ja/core/AtomS3R-CAM : 240MHz dual core、BMI270。現物リビジョン未確認。

次回: RestWindow/AsyncTilt接続のC++11ホスト試験、両ストリームのサンプル時刻と取消の競合、出所と現在品質の分離、初期Pの系統誤差モデル。3D/1kHz/長時間・実機/CI・純FP32・実画像/同期は未検証。基本方針と本番コードは変更なし。
