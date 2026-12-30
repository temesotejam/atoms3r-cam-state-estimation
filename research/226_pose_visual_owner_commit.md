# 226 姿勢ownerでの補正適用・watermark一体化とACK欠落
2026-12-30 JST / 開始main d95b1e17f26a7bb418656aa8cc2963cc246ce01b

## 問い・資料
#225のbeginApplyは予約であり実効果を保証しない。補正の実効果、適用済み画像のwatermark、外部ACKをどこで確定すべきか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引最新部分、#223/#225実headerとhost試験を確認。#225最終commitのpush workflow一覧は空、CI結果不明。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d95b1e17f26a7bb418656aa8cc2963cc246ce01b/include/pose_visual_retry_ledger.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d95b1e17f26a7bb418656aa8cc2963cc246ce01b/include/pose_visual_window_request.hpp
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html — SMPの排他には適切な同期が必要。割込みを止めるcritical sectionは短く、blocking/yield禁止。特定のRTOS版での実動作を証明する資料ではない。
- https://docs.m5stack.com/en/core/AtomS3R-CAM — 240MHz×2、最大30fps公称。12/30取得の英語版にはC126-CAM-V1Bも記載され、地磁気記述が旧版と異なる。実機revision・BMM150有無は未確認。既存方針は変更しない。

## 合成試験
S=補正候補stage、I=IMU状態進行、V=適用、X=停止、R=epoch変更と状態reset/再開、A=ACK通知、Q=reader観測。S<V<Aの全840順序、絶対期限4/6/9、鮮度上限3/5/9（抽象tick）、ACK有/欠落を直積。stage時に直前tick撮影・現在epochの画像と仮定。姿勢はスカラー整数、補正+10、IMU進行+1、revision単調増加。stage-onlyは古いsnapshotをそのまま書く意図的に弱い比較モデルであり#225実装の再現ではない。recheck-splitは適用時にepoch/revision/停止/時刻を照合するがwatermarkはACK時のみ更新。owner-commitは同じ再検査を行い、状態とwatermarkを同一ownerイベントで確定する。別の順序index式をoracleとし、全イベント後のowner状態とwatermark一致をassert。
V8上で試験関数を実行（Node CLI/実C++/RTOSではない）。各方式15120条件、計45360試行、適用条件oracle比較30240回、全assert PASS。

| 指標 | stage-only split | recheck split | owner commit |
|---|---:|---:|---:|
| 適用 | 11808 | 4764 | 4764 |
| 不正適用 | 7044 | 0 | 0 |
| うちrevision不一致 | 4896 | 0 | 0 |
| うちepoch不一致 | 3024 | 0 | 0 |
| reader時watermark不一致 | 3753 | 1620 | 0 |
| 最終watermark不一致 | 4392 | 630 | 0 |
| ACK欠落かつ最終不一致 | 2880 | 630 | 0 |

不正理由は重複する。全順序を均等に数えた合成反例であり発生確率ではない。試験コードblob 75dc99043af100b79d24f04014e683f8cdecedf4、実行関数と保存内容一致を確認。

## 次の設計案
ownerが最終認可・epoch・画像時刻・期限・観測一意性を照合し、補正状態とapplied watermarkを同一の直列化境界で更新する。外部ACKは確定済み結果の通知のみとし、欠落時はownerの確定snapshotを照会する。ACKから再適用を起動しない。owner内で確定できない外部効果はunknown扱いを維持し、状態再初期化/劣化通知を設計する。実画像poolは解放後に観測のみを渡す。#223のopenはseq厳密増加、retargetは窓内予算保持、#225は窓横断同seq許可・新seqで回数リセット。単純に両方のbeginを並べると拒否・二重予約の恐れがあるため、統合時は唯一の開始回数管理とframe/窓の二重上限を明文化する。

重要: revision厳密一致は重い補正計算の間にIMUが更新すると全棄却になる。周期TのIMU、計算時間d固定、開始位相一様、他の失敗なしならrevision一致率はmax(0,1-d/T)。200Hz(T=5ms)でd=1/2/4/6msなら80/60/20/0%、100Hzなら90/80/60/40%。理論試算であり測定ではない。10Hzの視覚試行、d=4ms、200Hzでは平均2Hzに落ちる理想化反例。したがって画像側で長時間保持するのは姿勢snapshotでなく時刻付き観測・残差とし、ownerで最新historyに対する補正/再伝播を行う設計を優先する。再伝播を長いspinlock内で行わない。短いpublish境界と単一ownerの計算責務を分離。画像鮮度不足や履歴不足は棄却して品質通知する。

## 資源・制約
固定metadata案: revision/epoch/確定seq各uint64_tで24B（既存フィールド再利用前、ABI未測定）。追加画像0B。照合O(1)、実補正/再伝播は別途O(N)等で見積もる。同期部分を100〜500 cycle/回、10Hz、480M cycle/sと仮定すると0.000208〜0.001042%（待ち時間・演算・OS除外）。一方で2channel×6msの1ペアを10Hzで処理すると6%の2core総CPU時間。追加ロック最適化より観測の無駄な棄却を減らすことを優先。スカラー試験は姿勢精度、実時間、メモリ順序、任意のRTOS並行、電源断、重複メッセージ、実際のhistory再伝播を保証しない。今回は本番コード、CI、基本方針を変更しない。

## 次
#226 revision棄却率とhistory再伝播予算の実C++比較、既存姿勢ownerの確定snapshot/watermarkと#225台帳の接続、#223/poolの一意の予算管理、#216予約/#217carry/#207 telemetryの統合、CI・実機評価。
