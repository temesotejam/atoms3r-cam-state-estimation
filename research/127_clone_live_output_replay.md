# 127: 遅延融合ownerと高周期姿勢出力の分離・bias変更時の再伝播

2026-12-26 JST。開始main e6e848112db7e2e8b34cacea52dafdc1f0505854。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、126、実gyro history/capture dispatch/owner transactionを確認。126 CIは24/24 success（host/target build、実機実行ではない）: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51848998712

## 問い
固定遅延ownerが画像を取り込む一方で、最新の実gyro時刻までの姿勢を200Hzで公開するには、ownerのq/P/clockを進めずに何を計算するか。103-107はowner自身の撮影時刻伝播とhorizon選択、077-084は遅延観測融合の検証。今回は公開専用のnominal姿勢の再伝播を対象とする。実owner/workerループは変更しない。

## 契約案
- 単一ownerで整合した epoch, revision, q, bias, logicalUs を採取。最新の受理済み実gyro時刻まで、同一epoch・連続区間のみ、既存CloneGyroHistory::advanceの補間/事前検査と同じ離散規則で、ローカルqだけを再伝播。P/clone/clock/transactionを変更しない。区間途中の失敗でも部分結果を公開しない。
- 出力 timestamp は最後に伝播した実gyro時刻でありwall時刻ではない。anchor時刻・出力時刻・最新gyro鮮度・revision・validを同一snapshotに含める。別coreへの公開は短いコピー/同期を別設計。未来外挿、位置、有効な現在共分散、絶対Yawを保証しない。
- 履歴不足、gap、epoch違い、非有限、逆時刻、過大鮮度はinvalid。履歴を無制限に増やさず、IMU-onlyへの安全なfallbackは別途設計。推定更新の時刻とAPI公開周期を区別する。
- qはbody-to-world、右乗算積分 q_end=q_anchor * Delta(b)。bias不変なら同じanchorと同じgyro区間について q_new_end=(q_new_anchor * inverse(q_old_anchor))*q_old_end が厳密。右側に同じ補正を掛けることは非可換回転で誤り。biasが変わればDeltaも変わるため原則再積分。anchorが移動した場合も旧anchorのキャッシュを無条件で使わない。将来はpreintegrationのbias Jacobianを比較候補とするが初期は正確な離散再伝播を優先。

## 合成検証
tests/clone_live_output_model.js の関数をV8上で実行。seed=127、200/400Hz、20/40/60/80ms、各300試行=2400条件。任意3軸piecewise constant rate成分 ±8 rad/s、anchorの右補正成分±0.15 rad、旧bias成分±0.05 rad/s、bias変化成分±0.10 rad/sを一様生成。doubleの同一離散積分を参照とし、biasを更新しない左補正との差を比較。絶対姿勢真値/連続時間真値/実センサ雑音との比較ではない。80ms等の履歴超過条件は仮に十分な履歴がある場合の数学比較。
- bias不変の左補正最大差 1.75e-13 deg、誤った右補正最大差 3.383 deg。
- bias更新を反映しない場合、角度差は ||delta_b|| * T (rad) 以下（SO(3)の距離と各指数写像の距離上界、離散積分の三角不等式）。全2400条件で確認。
- 16標本・等周期・最新実標本を終点とするcoverage算術モデル6408条件PASS。実C++履歴を呼ぶ試験ではなく、gapは対象区間の有無の単純化。

| gyro Hz | 遅延ms | 区間数 | 16標本で保持可（理想） | stale bias RMSE deg | 最大deg |
|---:|---:|---:|---|---:|---:|
|200|20|4|yes|0.116|0.190|
|200|40|8|yes|0.223|0.364|
|200|60|12|yes|0.338|0.543|
|200|80|16|no|0.461|0.697|
|400|20|8|yes|0.113|0.177|
|400|40|16|no|0.231|0.371|
|400|60|24|no|0.341|0.550|
|400|80|32|no|0.455|0.736|

## 資源と次の判断
現行include/clone_gyro_history.hpp (blob 22dd06e7ca8d54ab8c1722f2d0e9512c6500f9f9) は16標本、最大15区間。理想等周期では200Hzで75ms、400Hzで37.5ms、1kHzで15ms。50msの遅延なら400Hzでは最低21標本、1kHzでは51標本（jitter/処理遅延の余裕なし）。24B/sampleと仮定すると32標本化で+384B、64標本化で+1152B。ABI/実測は別途。容量はownerの実遅延測定後に決定する。
200Hz出力×最大15区間=3000 quaternion step/s、1step仮定1000 cyclesなら240MHz×2の全体0.625%（片core1.25%）。二巡の履歴検査、ロック、三角関数の実時間、OS等を含まない。固定16標本では追加永続画像0B、qローカル16B、出力メタデータ等は別。まず毎回replayを基準、必要時にのみrevision付きキャッシュ/バイアス補正を比較する。cache無効化を含むCPU比較は未実施。

## 一次資料
- https://arxiv.org/abs/1512.02363 （Forster et al., On-Manifold Preintegration, bias補正・SO(3)積分の背景、論文掲載DOI https://doi.org/10.1109/TRO.2016.2597321 ）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core、BMI270、カメラ最大30fps）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e6e848112db7e2e8b34cacea52dafdc1f0505854/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e6e848112db7e2e8b34cacea52dafdc1f0505854/include/clone_owner_transaction.hpp

## 次
固定容量C++公開専用replayを既存履歴/名目姿勢型と接続し、epoch/gap/不足/時刻/補正revision/棄却不変の回帰。既存16標本のまま不足を明示し、必要容量を実測後に判断。長時間3D統計比較と実owner loop統合は未実施。実機・CPU/RAM・同期・精度未測定。基本方針/本番firmware/CI設定は変更なし。
