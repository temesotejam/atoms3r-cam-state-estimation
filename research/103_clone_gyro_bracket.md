# 103: 撮影時刻でのgyro区間分割と有界preflight
2026-12-25 JST。開始main 2d87209c1673bc0031feda4ff5b14843efe7b2ab。README/AGENTS/PROJECT_POLICY/TINY_NN、索引、093/102、clone_atomic_propagation、lifecycle、owner transaction/mailbox、pose projection、locked camera pool、worker pumpを確認。102 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51667945580 は全24ジョブ成功。
## 問いと原典
撮影通知の時刻をownerの融合時計に厳密に合わせる際、gyro履歴の境界・欠落・遅延をどう扱うか。CloneLifecycle::beginはstamp==time、propagateCloneAtomicはstart==clock.time()、0<dt<=20msを要求。既存dispatchのbracket引数はcaller責任であり実履歴の保証ではない。OpenVINS公式 https://docs.openvins.com/classov__msckf_1_1Propagator.html 、 https://github.com/rpng/open_vins/blob/master/ov_msckf/src/state/Propagator.cpp は積分の両端でIMUサンプルを補間する設計。 https://docs.openvins.com/propagation.html 、 https://docs.m5stack.com/en/core/AtomS3R-CAM を2026-12-25確認。上流SHA未固定、外部コードコピーなし。
## 提案（ホストモデルのみ）
単一ownerに単調us時刻・3軸rad/sの最大16サンプルをepoch単位で保持。通知stampは撮影時刻に校正済みの値を想定し、driver timestampを露光中点と仮定しない。目標時刻が最新サンプルより未来ならwait、最古より過去ならstale、既に融合時計を通過したら棄却（巻戻しなし）。欠落区間をまたぐ場合は棄却。200Hz nominalに対しmaxGap=7.5msを仮定、20msのatomic上限以下。epoch不一致、非単調、非有限値も拒否。校正変更/gyro reset時は履歴epochを更新。時間だけではFIFO欠落を完全には識別できないため連番/overflow通知も必要。
区間[a,b]に対し実積分区間[lo,hi]を切り、alpha=((lo-a)+(hi-a))/(2*(b-a))、omega=w_a+(w_b-w_a)*alpha とする。各区間に対して同じomegaをnominal/F/QのpropagateCloneAtomicに渡す案。時刻差を先に整数で求めるため絶対時刻をfloatへ変換しない。全区間の事前検査を完了してから伝播、撮影時刻に到達して初めてcloneBuildPoseLinearizationとdispatchを実行する。未来bracket待機中に融合時計が対象stampを越えない方針、壁期限を並行監視。画像通知の期限切れはdropし通常伝播へ。全体のpreflightは履歴欠落に対して原子的だが、実伝播の数値異常が途中で起きれば既に成功した区間は確定済み。失敗時はそこから停止・再初期化等の明示的な状態遷移が必要（全P rollbackなし）。送信失敗時はcloneを作らない既存契約を維持、ただし撮影時刻までの通常伝播は有効。
## 合成検証
tests/clone_gyro_bracket_model.js の関数をV8 JSで実行。Node CLI未実行。seed=0x103cafe、開始時刻2^42us、4000〜6000usの不均一な刻み・各軸線形角速度5000条件、任意の開始/終了/分割時刻。解析積分と比較した最大絶対誤差 1.6653345369377348e-16 rad、分割前後の成分積分差 1.1102230246251565e-16 rad、最大区間数 15。これは成分ごとの積分であり任意軸回転のSO(3)積分やF/Qの同等性ではない。一般3Dでは回転非可換のため分割によって姿勢・共分散は変わる。欠落/順序/epoch/範囲など10異常と境界3件、1us刻み5000位相の撮影時刻を検査し全40023 checks PASS。実gyro雑音・露光・時計オフセットは未再現。
300deg/s一定・200Hzの理想位相モデルでは、直前サンプルに撮影時刻を丸めると最大 1.4997deg/RMS 0.8659deg、最近傍丸めでは最大 0.7500deg/RMS 0.4330deg。時刻分割はこの量子化誤差をモデル上除去できる。真の姿勢精度を保証しない。
## 資源見積（仮定）
16件*24B（uint64時刻+3 float、8B整列仮定）=384B、200Hz理想で最古から最新まで75ms。epoch/head/count等別。候補の全範囲preflightと実伝播の二巡なら最大15区間×2、区間リスト保持不要（ホストは配列使用）。実装で窓を変更しない単一owner、または短い値コピーが必要。30Hzで毎回サンプル間1箇所を分割する場合、通常200Hzに最大30回/sの追加伝播（15%）、平均実行時間をT msとすれば2コア全体の追加負荷=1.5*T %（例T=0.1/0.5/1msで0.15/0.75/1.5%）。preflight/OS/同期等除外。追加画像0B、実機RAM・CPU・精度未測定。非可換回転の誤差、物理Q合成、欠落時fallback、遅延出力再予測は未検証。
## 次
固定容量C++履歴・preflight・実atomic区間伝播のテストを作り、producer通知とowner dispatchへ接続する。gyro取得時刻・epoch/欠落情報と壁期限の実ログ、通知駆動worker、遅延姿勢の高周期予測、長時間雑音付き3D NEES/NISを継続。基本方針・ファームウェア・CI設定は変更しない。ローカルGit DNS失敗につきGitHub連携で保存。
