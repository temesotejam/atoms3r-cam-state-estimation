# 068: 固定容量C++ clone寿命・metadata
2026-12-23 JST。開始main fb2f189fcafb7718ba10912fe104bcbd8b79d2a6。README/AGENTS/PROJECT_POLICY/TINY_NN、全進捗索引、061/067、clone_joseph_update.hpp、067モデル、CIを確認。067索引コミットのpush workflow検索は空（doc-onlyコミット）。実機未接続。

## 問い・原典
067のclone複製と周辺化を、追加の行列bufferなしで固定容量float配列に実装できるか。OpenVINSの https://docs.openvins.com/classov__msckf_1_1StateHelper.html および https://github.com/rpng/open_vins/blob/master/ov_msckf/src/state/StateHelper.cpp のclone/marginalizeを再確認。上流SHA未固定、コード移植なし。CPU公称240MHz dual coreは https://docs.m5stack.com/en/core/AtomS3R-CAM 。

## 実装・契約
include/clone_lifecycle.hpp。既存CloneCovarianceに6→9/9→12の完全相関augmentation、12→9の観測clone昇格、inactive領域ゼロ化をin-placeで実装。昇格は更新後の[0..5,9..11]選択でありSchur complementではない。コピー順はsourceを上書きしない。active dimensionとnominal姿勢はcaller管理、promoteは12状態でのみ呼ぶ契約。有限性/PSDを新規検査しない。
CloneLifecycleは単一owner用metadata。正確な現在伝播時刻でのみbegin、同時pending一件、epoch/単調seq/参照時刻/線形化revision/校正revisionを照合。ticket不一致・結果期限・観測失敗は補正不可でも有効bankなら新参照へ進む。epoch/seq不一致のcompletionはpending非破壊。seedならslot6..8、pairならslot9..11を保持し、eligibleのときJoseph採否とnominal注入を決定してからlive covarianceを昇格すること。finishはmetadata判定であって融合commitではない。seqはepoch間も単調、epoch/時刻/revisionは再利用しない契約（revisionの一意性はcaller責任）。
067との差: 校正変更時に古い参照を再使用する妥当性は未確認なので、beginでcal違いを検知した場合はreseed、pending中のcal変更ならinvalidateとした保守的候補。基本方針・既存ファームは不変。50ms入力期限、20/50ms結果期限比較、140msペア上限は暫定。無応答workerの取消/所有権回収は未実装（epoch resetまたは対応するcompletionが必要）。D/C immutable snapshot、実際のカメラ時刻通知、atomic transactionは次段階。

## ホスト検証
tests/clone_lifecycle_host.cpp、seed68001。ローカルGit接続DNS失敗のため、既存ヘッダから実際に使用するCloneCovariance定義（float p[12][12]）のみ同一の最小ヘッダでg++ -std=c++11 -O2 -Wall -Wextra -Werror実行、ASan/UBSan別実行ともPASS。完全な既存ヘッダとの統合は新CIで確認予定。
結果: cases=600 schedules=392 eligible=8 checks=351517 ticket=56 metadata=104 covariance=576。600条件でfloat Gram入力の各要素を独立index mapと完全一致照合、inactiveゼロ、合成posterior昇格、6状態周辺保持を検証。392 scheduleで遅延境界・時刻違い・多重pending・epoch/revision/cal/bank不一致・重複を検証。別途epoch越しcompletion・校正再seed・ペア期限超過。eligibleは補正の許可候補件数であり融合成功率ではない。合成posteriorは実Joseph出力ではない。ホストテスト対象のblob SHAは header 448493e745beb3f12c6ea451cd2b57d8169610f2 / test 40d4ecc498d7be6e12252b3ad0f114c0921ae278、GitHubから再取得して一致確認。既存CI host jobに回帰追加（新CI結果未確認）。

## 資源
ホストsizeof: P 576B、ticket 56B、Lifecycle 104B（pending ticket内包、外部ticketを保持すれば別56B）。追加行列scratch 0B、画像0B、動的確保0。augmentationのcopy書き込みは6→9で45要素、9→12で63要素、昇格45要素。inactive clearは最大144要素検査、6/9状態で108/63個ゼロ化。copy自体は追加丸めなし。仮にライフサイクル1000cycleなら240MHzで片コア4.167us、10/30Hzで2コア合計0.00208/0.00625%。分岐・ゼロ化を含む実サイクル、stack、同期、伝播・Josephは未計測。これらの合成精度は実姿勢精度ではない。

## 次回
新CI確認。物理D/C snapshotからrank別Hを生成するC++部品と061の独立差分照合、次いで共分散伝播・名目姿勢のtransaction、無応答workerの安全な取消と共有bank同期。実機時刻/校正/負荷評価。
