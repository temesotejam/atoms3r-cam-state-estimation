# 160: C++温度校正rebaseの局所preflightと境界seed

2026-12-27 JST。開始main 1a53c6fdb7562edde61eec7e8ef2dda8e5a809b7。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、159、thermal history/live output、owner transactionを確認。

## 問い・設計
159の残差座標変換を実際の固定容量C++温度履歴で実装し、失敗前後の局所状態を検査する。旧epochで姿勢・共分散を最新gyro境界まで伝播済み、producer/視覚dispatch停止・旧ticket drain済みであることを呼出側の前提とする。rebaseAtLatestは実履歴の最新生gyro・温度補正・温度観測時刻を参照し、同一観測に対する新補正値を受け取る。新epoch単調増加、境界一致、温度有効期限（境界時点）、非有限値、直前欠落、補正済み角速度の軸別jump許容値を検査する。残差計算はdouble中間、float保存。全検査成功後のみ履歴を同じ時刻/生gyro/温度観測時刻で1点seed、残差を更新する。旧epochは拒否され、2点揃うまでlatestTimeはcount。旧時刻のreplayも拒否。校正変更は姿勢の観測ではなくq/P/累積品質を変更しない。許容値は呼出側指定であり今回1e-6 rad/sは試験設定。実温度が同じ物理観測であること、新epoch producerのモデル更新、古い視覚ticketの破棄、revision/clock/共分散更新は本メソッドが保証するものではない。owner-onlyの局所不可分性でありcross-core atomicではない。

## ホスト実測
ローカルgit接続はDNS失敗。GitHub連携で読んだ元ヘッダをPC環境へ転記しgit hash-objectで元blob a19a4d14adee62d5a2725f7e571a245daa07b8e3 と一致を確認。g++ -std=c++11 -O2 -Wall -Wextra -Werror、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie で tests/clone_thermal_rebase_host.cpp を実行。
両実行とも3744成功条件（3周期×39履歴長×32校正差）、22467拒否検査PASS。16点ringのwrapを含む2〜40点、200/400/1000Hz、2^55us基準。旧epoch、新epoch非増加、境界ずれ、期限超過、観測時刻相違、Inf、温度未取得、gyro欠落、極端な補正による数値桁落ちを検査。通常条件の最大補正済み角速度差 5.96046448e-8 rad/s（約3.42e-6 deg/s、軸別最大）。これは固定生gyroでの局所計算整合性、実機角度精度ではない。PC sizeof履歴784B（変更前と同じ）。試験blob: header bf2dd43490b8b2bb87197abebb15993d442896f8、test 77355698bcfc611531e3461f933646a6c4e78981。
再現例: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_thermal_rebase_host.cpp -o /tmp/thermal_rebase && /tmp/thermal_rebase

## 資源と制約
追加永続RAM/画像buffer 0B、通常運転の追加演算0。局所seed SampleはPCレイアウト48B、next 12Bとdouble中間/スタック等は別。校正変更のみ仮に2000 cycles/回、1Hzなら240MHz×2に対して0.000417%（理論、ESP32-S3 double処理・停止待ち・compiler未測定）。新epoch出力再開には理想200Hz 5ms、400Hz 2.5ms、1kHz 1ms以上の次標本待ちが必要。旧worker drain時間は含まない。floatの連続性判定は境界rawに限る。将来温度やモデル不確かさの誤差保証はない。

## 一次資料
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （2026-12-27確認、公称240MHz×2）
- https://docs.openvins.com/propagation.html （2026-12-27確認、IMU biasの加算誤差状態と測定モデル。今回の局所契約は独自設計）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/1a53c6fdb7562edde61eec7e8ef2dda8e5a809b7/include/clone_owner_transaction.hpp （既存owner reset/stopとmailboxの契約）

## 次
局所rebaseとowner/clock/ingress/mailboxの全体commitを接続し、失敗時の部分更新を防ぐ。旧ticket drain後の新epoch seed、同時欠測、実nominal kernel比較、CI登録/ESP32-S3ビルドを継続。今回の本番・CI・基本方針は変更なし。実機・実画像・実温度・targetビルド/実CPU未検証。
