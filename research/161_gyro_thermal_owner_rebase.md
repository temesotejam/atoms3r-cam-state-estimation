# 161: 温度校正rebaseと実owner transactionの接続候補

2026-12-27 JST。開始main 30becb83791270c4a027420a788e5f81c8d8fc13。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引160、実thermal history/live、owner transaction/mailbox/transport/lifecycle/ingress/capture tagを確認。

## 問い
局所rebase成功後にowner resetが失敗するとhistoryとclockのepochが分離する。逆順ではreset成功後の局所rebase失敗でcloneを失う。そこで固定historyの一時コピーに対して局所rebaseを実施し、owner reset成功後のみコピー・残差・revisionを確定する。既存resetはclockをstageしtransport resetの成功後にcloneをdiscardする。通常のowner運転には変更なし。既存の6x6慣性共分散・姿勢・時刻・累積品質は保存（固定係数間の決定論的bias座標平行移動。新係数不確かさの追加は別途必要）。

本adapterは単一ownerの局所commitであり、producer停止ACK、capture gate close、ingress drain、旧worker ACK drain、公開停止は呼出側前提。boolは同期原語ではない。pending/draining/active ticketを拒否し、旧ACKを受理するまで新epochの視覚dispatchを許可しない。旧ACK破棄はexpire/abandonとclone discardを整合させる別操作。停止タイムアウト時は再開しない。新epochのproducer/温度model/ingress/publicationはまだ未接続。既存CloneImuRecordは温度観測を運ばないため別途対応が必要。clockとtransportはframe seqをリセットしない。新epochで旧seqを再利用しない。

## 検証
V8の独立有限状態契約モデル: 576条件、成功2、棄却574、1154 checks PASS。これはC++実装や並行性の検証ではない。実headerを使うC++回帰128条件を追加（未コンパイル・未実行）。idle/seed/pending/draining、失敗不変、温度観測時刻不一致、revision飽和、6x6 marginal、旧epoch拒否、新seedを検査する。PC git ls-remoteはDNS解決失敗、GitHub連携から取得。C++/ASan/UBSan/CI/target未実行。

再現: node tests/gyro_thermal_owner_rebase_model.js
C++予定: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_thermal_owner_rebase_host.cpp -o /tmp/thermal_owner && /tmp/thermal_owner

## 資源
前回のPC sizeof(history)=784Bを一時コピーする（今回未測定）。2回のcopyで1568B相当の論理転送、12B bias作業域、resetの局所clock等のstackは別。永続追加0B、画像buffer追加0B、通常経路の追加演算0。clone discardは12x12の108非慣性要素をzero化。仮に校正変更5000 cycles/回、1Hz、240MHz×2なら0.00104%（理論仮定、待機・メモリ帯域・実compilerは未計測）。一時コピー最適化はtarget stack/時間測定後。worker待機上限は未確定。実機・実画像・実温度は未検証。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-27確認、240MHz dual core）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （2026-12-27確認、SMPでは片core割込停止だけでは排他不可）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/30becb83791270c4a027420a788e5f81c8d8fc13/include/clone_owner_transaction.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/30becb83791270c4a027420a788e5f81c8d8fc13/include/clone_thermal_gyro_history.hpp

## 次
C++回帰の実行、既存nominal kernel接続、温度付きIMU ingress、producer停止ACKとgate再開の全体契約、旧snapshot無効化、同時欠測。基本方針・本番・CI変更なし。
