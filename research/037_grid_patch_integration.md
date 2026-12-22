# 037: 比較ファームで可変特徴点の共有カメラ追跡を統合
2026-12-22 JST。開始main 431469a7fae109a79a936358bf04ad1eca0eb029。README、AGENTS、PROJECT_POLICY、TINY_NN、research索引、036、selector/consumer/gate/tracker、既存host test、カメラtask、PlatformIO/CIを確認。036のCI run 50961967544は全11 jobs success。

## 問いと原典
固定16点の比較基準を残して、画像内の0～16有効セルを同一leaseで追跡・再選択し、計算量と分布を診断できるか。Shi & Tomasi, Good Features to Track, CVPR 1994, DOI 10.1109/CVPR.1994.323794, https://publications.ri.cmu.edu/good-features-to-track (品質判定の出発点。実装は036の疎な整数近似)。M5Stack公式 https://docs.m5stack.com/ja/core/AtomS3R-CAM : 240MHz dual-core、GC0308最大30fps、8MB PSRAM。今回の実装は既存リポジトリの上記開始SHAを基準にする。

## 実装
SharedPatchConsumer::poll の固定16点APIを維持し、同じpollImplにpollGridを追加。旧参照の有効slotのみIMU予測・SAD・局所逆検査を実行、対応座標を値コピーした後に現画像の144候補を評価し、同じleaseでcaptureGridFeaturesにより再シードする。セルIDはmaskのbit。無地で0点ならbank/gateを無効化し次の有効画像でseedする。観測がなくても新参照保存に成功すれば次に利用可能。逆方向の独立性（旧観測が有効でも新参照保存失敗なら公開不可）は既存gateの保守的契約を維持し、今回は変更しない。選択・追跡maskは公開済み観測の保証ではない。画像解放後のepoch/期限チェックを維持。ロック待ちを含む厳密な期限保証は依然未解決。

新比較env imu-camera-y8-grid-patch-task は既存imu-camera-y8-patch-taskを継承し、core0/priority1/約10Hz/8KiB stackを維持。既存fixed-point envもCIに残す。1秒窓のgrid_diagに選択試行数、空選択数、選択点/追跡通過点の合計、最終試行の新選択mask/旧参照追跡mask、選択の最大/合計経過usを出力。未試行の窓ではmask=0、attemptsで区別。選択時間はcapture時間を含まず、プリエンプトを含む経過時間でCPU占有時間ではない。既存patch_diagのSAD候補数は公開された観測のみの集計なので全計算量ではない。出力は既存の非同期ログを利用し、診断レコードを1秒あたり1件増やす。姿勢補正はしない。

## 定量試算
参照bankとgateは固定容量のまま。追加画像バッファ0B。GridSelectionは前回PC sizeof 66B。今回のGridDiagnosticsのフィールド論理容量13B（アラインメント/スタック実測未確認）、追加診断カウンタ等も必要。最大画素比較数は (50*N+81*min(4,N))*64、Nは旧参照有効点数。選択は毎有効入力144候補×16勾配で一定。前回の仮定（SAD10cycles/画素比較、選択97920cycles/枚、240MHz×2コア）を維持:
|旧点数|最大SAD比較|合計ms/枚|10Hz 2core負荷|
|---:|---:|---:|---:|
|16|71936|3.405|1.703%|
|8|46336|2.339|1.169%|
|2|16768|1.107|0.553%|
|0|0|0.408|0.204%|
実機時間・PSRAM・RTOS・投影・コピー・ロギング等を含まない。0点は旧参照なしの再選択試行。点数や空間分布は姿勢推定精度と同義でない。

## 検証と保存
新規 tests/shared_grid_consumer_host.cpp は既存pool/history/gate/selector/trackerを用い、0x8001の2セル、(+1,-1)移動、重複、空参照→再seed、lease解放後のepoch reset/期限超過を回帰条件とする。既存fixed testも維持。今回ローカルgit ls-remoteはDNS解決失敗、connectorからmainへの各ファイル書込みと再取得一致を確認したが、新規C++コンパイル・実行は未確認。最終コードコミット f675448ee1fd6e62d82d1dc81f857f0ed9867957 のpush CIは照会時点で未取得（空配列）。途中コミットのCIは完成状態と区別する。新envのビルド・実機・実画像・校正・CPU余力は未確認。

## 次回
新規CI結果と回帰の確認を最優先。次いで画像の対応点から小角度3軸回転残差をロバスト推定するホスト比較（並進・集中点・周期模様・動的物体の反例を含む）、公開と実行のSAD計数分離、実機余力probe。基本方針は変更しない。
