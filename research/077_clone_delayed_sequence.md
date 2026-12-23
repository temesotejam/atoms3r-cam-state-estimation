# 077: 遅延画像補正と物理IMU伝播の連続回帰（平面基準）
2026-12-24 JST。開始main 8ae4b8aa6116f47280f73bd0a9d369f1ddd047d3。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、076、既存atomic propagation/visual commit/lifecycle/visual Jacobian/Josephと既存host回帰を確認。076 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51418451717 は22 jobs全success。実機未接続。

## 問い
実際のclone生成と遅延中の伝播、棄却後の参照昇格、期限切れと再seedを組み合わせた場合、バイアス補正を進めながら絶対方位の未観測性を維持できるか。相対観測のみ（重力・磁気なし）では任意の共通world回転がgauge。右誤差のgaugeは各姿勢の R_i^T v、biasは0。D=C R_obs^T R_ref C^T の左微小変化は D C d_ref - C d_obs。従ってHのgauge積は零。これは単一時点の必要条件であり、非零注入と再線形化を跨ぐ3Dの整合性を保証しない。
原典: Solà https://arxiv.org/abs/1711.02508 (v1, 2017)、OpenVINS https://docs.openvins.com/fej.html （一般VINSのFEJ、重力ありのglobal yaw/translationの議論。今回の姿勢のみモデルにそのまま適用しない）、M5Stack https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual-core、カメラ最大30fps）。上流SHA未固定、外部コード移植なし。

## 実行済み独立ホスト思考実験
tests/clone_delayed_planar_reference.py、Python/NumPy double、決定論的。200Hz、6011ステップ(30.055s)、真の角速度z=.3rad/s、gyro=.33rad/s、初期bias=0、初期bias分散=.02、sg²=1e-5/s相当、sb²=1e-7、観測標準偏差仮定.02rad（実観測はノイズを加えず真値）。10Hzで300枚、通常10ms遅延、17枚毎55ms遅延でinvalidate、11枚毎利用不可。50ms期限は既存暫定値。2初期yaw分散(.02/.22)×6011stepを実行。seed18, accepted240, skip25, invalid17（各run）。最終bias絶対誤差0.000247795rad/s、yaw誤差0.427132deg、IMUのみ51.660740deg（同じ初期姿勢/真値/固定bias誤差）。最小固有値-6.83e-17（丸め相当）。初期yaw分散に加えた0.2rad²の共通gauge成分は最終Pにも保持、差分の最大絶対誤差3.12e-14rad²。推定値不変も検証。理想合成モデルの比較であって実画像・実機精度、確率校正、一般3D NEESではない。
再現: python tests/clone_delayed_planar_reference.py （NumPy必要）。

## C++回帰を追加（実行未確認）
tests/clone_delayed_sequence_host.cpp は既存ヘッダの実F/Q/nominal、augmentClone、lifecycle、visual commitを直接使用するtest-only owner。同一日程、C=Rx(90deg)、実名目クォータニオンからD、合成QR行50I、真値相対回転からrhs（平面軸のみ）を作成。毎stepの対称・inactive零・有限・jitter付きdouble Cholesky、画像ごとのH gauge、時計不変、revision、seed/skip/invalidate/再seed、初期yaw分散差の維持を検査する。期待数値の許容閾値は暫定（yaw<.02rad、bias誤差<.001rad/s、gauge差分誤差<.005rad²等）。C++のコンパイル・実行はローカルGit DNS失敗で未実施、CIに追加したので結果待ち。Python結果と混同しない。3D任意軸運動、画像QR実生成、並列bank所有権、実タイムスタンプ分割は未実装。

## 資源評価
製品実装は変更せず、既存主要状態/作業領域の単純和: P576 + nominal60 + lifecycle104 + snapshot128 + atomic scratch408 + Joseph scratch2016 + result628 = 3920B（過去のhost sizeofを合算、同時確保仮定、整列/追加メタデータ/stack/画像を除く）。両scratchの寿命を排他にできるなら最大2016Bに共用して408B節約可能だが現時点では実装せず。12状態伝播の主要252 MAC/step（071）、200Hzで50,400 MAC/s上限、10Hzでrank3 Josephの密行列APだけ1728 MAC/回、17,280 MAC/s上限。全体演算量ではない。実時間未測定、CPU余力判定にはコア別p99と期限測定が必要。

## 次回
新CIのC++連続試験結果を確認し、失敗なら修正。非平面3D・非零補正後のgauge整合、独立double参照とNEES、owner seed/resetの本体化、実画像worker/bank接続と実機診断を進める。既存方針とファームウェア不変。
