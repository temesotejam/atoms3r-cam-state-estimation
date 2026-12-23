# 064: 時刻付き視覚QR tail診断と窓集計
2026-12-23 JST。開始main f0fca77dad49d6b420278593e7b6610c37a4ac76。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、060/063、QR/candidate/カメラ診断/ログ記録の実ソースを確認。063のCI run https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51264327804 は全22 job success（hostおよびESP32比較envを含む）。実機未接続。

## 問い・原典
既存の時刻付き診断で、QR残差エネルギーを画像取得や姿勢補正を変更せずに計測できるか。https://docs.openvins.com/update-compress.html と https://docs.openvins.com/update-null.html を再確認（上流コミット未固定、コード移植なし）。ハードウェア仕様 https://docs.m5stack.com/ja/core/AtomS3R-CAM 。

## 変更とログ契約
ASE_VISUAL_QR_DIAGNOSTIC 環境のみ。既存 visual_qr_diag の同じ行に tail_partial_n/df/ssq (rank0..2) と tail_full_n/df/ssq (rank3) を追加。並進rank成立後、candidateまたはnoRotationかつdf>0の試行を、鮮度ゲート前に集計する。無効・spread・並進退化を0残差として扱わない。expiredも集計対象。dfは観測自由度の合計、ssqは白色化残差二乗和の合計。n=0/df=0なら平均の定義なし。窓ごとにリセットする。相関がある連続フレームなので、窓合計を独立chi-square検定には使わない。full/partialを混ぜず、部分rankでは弱い回転方向の切り捨てが残差に含まれうる。
visual_qr_sample は従来通り同一epoch/鮮度確認を通過した最後の候補のみ。tail_ssq/tail_dfを同一行へ追記し、画像ペア時刻/epoch/rank/行と対応を保持。historical=1であり現在姿勢や最新epochでの有効性を保証しない。窓に候補がなければ出力しない。姿勢補正、観測採否、ランク閾値、画像取得、基本方針は不変。rawログは未校正で、ログ欠落にも注意。

## 検証
既存 tests/timed_visual_candidate_host.cpp の100合成条件にdf=26、有限非負のT<1e-4のassertを追加。1点の水平測定値に+1pxを加えた条件ではrank3 candidateのままT>0.01を期待する（ゲート未有効化）。ローカルgit ls-remoteはDNS失敗。Python/NumPyで同等のFP32入力・行列を生成し、独立double最小二乗で100条件の最大T=3.445846e-9、1px摂動T=7.877876、df=26を実行確認。これは新C++の直接実行ではなく期待値の参照計算。新CI結果未確認。
既存 queued logger の容量768B（include/diagnostic_log_record.hpp）。uint64最大20桁、uint32最大10桁、%.8gに保守的な14文字を割り当てた文字数計算（改行含む）は diag 535B/sample 406B。終端NUL込みでも収容可能、追加レコードなし。実際のprintfとUSB転送は未計測。

## 資源・限界
追加集計はuint32 4個+float 2個=24B（局所変数論理容量、ABI/stack実測なし）。有効試行あたり2整数加算+1浮動小数加算と分岐。追加画像0B、動的確保なし。仮に100cycle/試行なら240MHz片コア0.417us、2コア合計10Hz 0.000208%、30Hz 0.000625%。フォーマット/キュー/USBの費用は含まない。追加ログの保守的文字数上界は2行合わせて219B/窓（1秒程度、実時間は別計測）。実画像でのT/df、回転精度、CPU、ログ欠落、stack余裕は未検証。誤補正を抑えるゲートはまだ有効化しない。

## 次回
064 CI確認。12状態cloneの時刻契約とJoseph共分散更新・姿勢reset JacobianのFP32数値安定性、PSD/ゲージ方向、外れ値gateの状態非変更を検証する。実機ログを得られればrank別T/dfとlogger dropを照合。
