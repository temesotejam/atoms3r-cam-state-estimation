# 067: 時刻付きclone寿命と参照昇格の契約
2026-12-23 JST。開始main 69d7c9d76bd44a7e3be4eede3b18190a0d287495。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗、061/065/066、frame_reference_gate/shared_patch_consumer/rotation_prediction/clone_joseph_updateを確認。066 CI run https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51295790764 の22 jobs全成功をAPIで確認。実機未接続。

## 問い・原典
https://docs.openvins.com/classov__msckf_1_1StateHelper.html の stochastic clone と marginalize、および https://github.com/rpng/open_vins/blob/master/ov_msckf/src/state/Propagator.cpp の伝播後cloneを参照（上流SHA未固定、コード移植なし）。https://docs.m5stack.com/en/core/AtomS3R-CAM の公称240MHz dual coreを試算に使用。066のJoseph部品に、画像処理で遅れて到着する結果を誤って適用しないための最小契約は何か。

## 設計と現行コードとの差
既存FrameReferenceGate::finishはcapture成功時、観測の有無に関係なく画像参照を進め、publishは別の消費型ticket。SharedPatchConsumerは画像lease内で旧パッチを追跡してから同一bankに次の参照を保存する。ObservationにはrefStamp/stamp/epoch/seqはあるがrefSeq、線形化D、校正revisionはない。現在の姿勢履歴は共分散相関を保持しない。したがって現在の診断値をそのまま融合に接続しない。
候補契約：推定器の単一ownerで、画像時刻と現在の確定伝播時刻が一致した場合のみclone生成。過去の画像通知を現在姿勢で代用しない。将来は有界イベント遅延/IMU補間または履歴再構成が必要。未処理観測は1件。epoch/seq/refSeq/refStamp/stamp/線形化revision/校正revisionをticketに結合。cloneを変える重力・視覚補正等が起きた場合はrevisionを進め、古い線形化を使用しない（通常IMU伝播のみでは固定cloneの平均は変化しない）。実装ではDとCもimmutable snapshotとして記録・照合、revisionの一意性/overflowを規定すること。校正変更後の新画像参照再利用の可否も要検証。
物理bank成功かつ入力期限内なら、観測なし・innovation棄却・結果期限超過でも新画像参照に進める候補設計。旧参照と観測cloneは融合採否確定まで保持。成功時は更新後の共分散/平均から新参照を昇格、棄却時は更新前のlive cloneを昇格する。bank失敗/入力期限超過/epoch resetで参照無効。重複ticketは状態を変えない。観測棄却と参照更新は別。最大入力/結果年齢は暫定50ms（比較で結果20msも使用）、pair上限140ms。モデルはfinish時にcaptureと採否をまとめた単一ownerの抽象化で、既存bankの非同期上書きやatomic同期を実装していない。遅延が原因で有効観測が取れない場合はIMU基準へfallbackし、時間を偽装しない。

## 共分散の寿命
状態順 current(3),bias(3),reference(3),observation(3)。初期6→9、次9→12のaugmentationは元のcurrent 3行列を複製する index map [0..n-1,0,1,2]。独立clone雑音なし。同時刻で特異なPSDが正常。昇格は更新済み12行列から [0..5,9..11] を選択して9行列を得る。古い参照を条件付けするSchur complementではない。破棄時の6状態は [0..5]。固定12x12配列のinactive部分を推定器が誤利用しない契約が別途必要。

## 検証
tests/clone_lifecycle_model.js、seed67001。今回のJS実行環境で実行（Node CLI未実行）。結果: {"cases":600,"schedules":672,"fused":8,"late":672,"checks":7106}。600共分散条件で完全相関clone、独立latent-factor参照による2回目clone、更新後block選択、現在周辺分布の不変を照合。posteriorは合成因子であり実Josephの再試験ではない。7遅延×capture/usable/gate各2×6不一致×2結果期限、計672件の決定論的metadata schedule、過去時刻clone拒否672件、採用8件、全7106 assertions PASS。epoch越し古いcompletionの新pending非破壊も検証。合成スケジュールは実機の成功率や画像精度を表さない。JS倍精度、時刻は安全整数範囲、C++/FP32/並行task/実データ未検証。

## 資源
固定float共分散6x6=144B、9x9=324B、12x12=576B。9→12の増分252B（63要素、対称なら33独立要素）。昇格時、先頭6x6を保持して参照3行列だけ差し替える方式なら45要素コピー、追加画像0B。実装次第で別出力を用意する場合324B増。ticketのuint64 6個（epoch,seq,stamp,refSeq,refStamp,revision）+校正revision uint64 1個=56B論理容量、D/Cを各Quat 16Bで記録する場合+32B、計88B（ABI/追加状態/同期領域別）。仮に1ライフサイクル1000cycleなら240MHz片コア4.167us、10Hz 2コア合計0.00208%、30Hz 0.00625%。行列伝播・同期・Joseph・画像取得は含まず実測でない。数値精度は選択/コピーのため新しい演算丸めはないが既存Pの精度に依存。

## 次回
固定容量C++でclone augmentation/promotionとmetadataを分離実装、完全相関/epoch/同一時刻/重複/期限境界・FP32回帰。続いてD/Cからの物理H構築、共分散伝播のブロック化、実機時刻契約と校正、共有負荷検証。基本方針・既存ファーム・CIは変更しない。
