# 092: 単一ownerの観測診断集計・64bit識別子契約
2026-12-24 JST。開始main 4639c22137257d51d2ef953f4fa7c62d4e5709b7。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、091、lifecycle、visual commit、axes、Lag、既存回帰を確認。091 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51563650869 は22/22成功（host含む）。
## 問い
実owner APIからの診断を、epoch/cal/mode/画像世代の混同や重複なしに集計できるか。既存Lagの32bit IDへ外部64bit IDを単純切り詰めると、2^32離れたIDが衝突する。時刻だけ一致しても画像世代が異なる場合は連続ペアではない。参考: NIST https://www.itl.nist.gov/div898/handbook/eda/section3/eda35c.htm （等間隔自己相関）、OpenVINS https://docs.openvins.com/ （疎特徴の視覚慣性融合）。2026-12-24閲覧、外部コードコピーなし。ここでは有効隣接ペアのPearson記述統計であり標準の自己相関・独立性検定とは異なる。
## 実装
include/clone_innovation_monitor.hpp。単一owner専用、外部epoch/cal/mode/seq/stampは64bitのまま保持。各Lagはprivate固定IDを使用し、明示resetで6軸集計を全消去（報告後に呼ぶ）。同epochの窓更新でwatermarkを保持し、古い完了を再消費しない。新epochでwatermarkを初期化する。modeは物理軸、正規化、処理規約を表すowner管理ID。mode/cal変更は明示resetが必要。単一ownerが正しいpending ticketと確定したcommit statusを渡す。unmatched/invariantは無変更、seedは鎖のみ切断、matched skip/invalidatedや診断ticket不一致は欠測として時刻を消費。refSeq/refStampの双方が前回完了と一致しなければ鎖を切る。acceptedはゲート後ではなく最終姿勢補正採用済み集合。採否・姿勢・Pは変更しない。上位ownerの同期やモードID割当、明示reset前のレポート責務は未実装。4096ペア上限は既存Lagの軸別凍結を継承するため比較時は各軸の窓長に注意。
## 回帰設計（新規未実行）
既存clone_pair_diagnostic_host.cppにmonitorを接続。20frameで従来の手動Lagと全6集計のcount/rho完全一致を期待し、seed/完了重複、unmatched、2^32差のepoch/cal/mode、同時刻・異世代、無効reset、同epoch窓reset後のreplay、診断ticket不一致、新epochを追加検査。既存CIの同じhostステップで実行する。ローカルgitはDNS解決不可を今回確認、新C++試験は未実行。実画像精度は不明。
## 資源試算
6 Lagは既存ホストsizeofから336B、64bit metadata 40Bとbool 1Bで377B（8B整列なら384B、実sizeofは未測定）。診断snapshot 148〜152Bと物理軸作業100〜112Bを合わせ主要領域625〜648B（stackその他別）。追加画像バッファ0、追加行列計算0。既存axes最大162主要乗算、6 Lag最大30主要積/観測、30Hzで5760回/s。10cycles/主要積と240MHz×2を仮定した部分負荷0.012%、除算・平方根・分岐・ログ・転送除外。追加metadataは固定回数64bit比較・更新のみ。公式 https://docs.m5stack.com/en/core/AtomS3R-CAM 。実機CPU/RAM/遅延未測定。
## 次
新CI確認、実画像workerと単一融合ownerの接続に向けてmailbox/seed/期限/epochの実装監査、長時間雑音付き3D NEES/NIS、実機比較ファーム準備。既存ファームウェア・方針不変。
