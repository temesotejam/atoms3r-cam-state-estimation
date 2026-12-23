# 076: 固定容量C++の視覚補正と参照昇格の一体commit
2026-12-24 JST。開始main 122958f66682370b37a693227961df67fb67b26d。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、065/069/075、lifecycle/Joseph/visual Jacobian/atomic propagation/tilt、CIを確認。075 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51405194174 は22 jobs全success。実機未接続。

## 問い・原典
非同期画像の観測結果を受け取る際、既存12状態Joseph/resetと右誤差の名目姿勢・bias注入、時刻管理、9状態への参照昇格を、Pの追加バックアップなしで整合させられるか。Solà https://arxiv.org/abs/1711.02508 (v1, 2017) の局所右誤差/名目注入/reset、OpenVINS https://docs.openvins.com/classov__msckf_1_1State.html のclone管理と https://docs.openvins.com/gs-calibration.html の同期・校正を参照。上流SHA未固定、外部コード移植なし。既存069の座標規約 R_i IMU->world, D=C R_obs^T R_ref C^T を維持。

## 実装
include/clone_visual_commit.hpp はpair完了のみを扱う単一owner用部品。ownerが画像追跡と同じD/Cおよびticketを固定snapshotとして保持し、worker返却ticketの7項目を照合する。実際のD/C生成、workerのコピー/寿命、bank所有権、画像時刻とcloneの一致はcaller責任。通常IMU伝播はrevisionを変えず、clone線形化を変更する補正はrevisionを増やす。revision wrapは補正拒否。lifecycleの作業コピーでfinishを先に判定、未一致/次元不変条件違反はowner stateを変更しない。seedは別経路。正常bankだが観測棄却なら未補正の観測cloneを昇格、bank失敗/世代違い/入力期限超過ならcloneを破棄し6状態に戻す。既存の期限50msは暫定。eligibleの場合のみ既存H生成、Joseph/resetを実行し、現在姿勢・参照姿勢・観測姿勢に右Exp(dx)、biasにdx_bを加算した候補を検証する。maxAngle<=0.5rad、maxBiasDeltaはcaller指定で物理的校正値ではない。全候補成功後にPと名目を確定し、補正後の観測cloneを新参照へ昇格し旧参照を周辺化、n/clock/revisionを整合させる。時刻は画像結果到着で巻き戻さない。観測棄却時でも参照寿命は変わるので全P不変ではなく、現在姿勢/biasと選択した未補正Pを維持。scratch/resultは失敗時の不変保証なし。事前の名目/P妥当性をcallerが保証し、owner invariant破損時は復旧経路へ。別taskに対するatomic publishではない。snapshotはconst参照で扱うだけで共有メモリ同期は保証しない。

## ホスト検証
git clone/ls-remote DNS失敗のためGitHub連携から得た実ヘッダ4個を転記、全blob SHA一致（tilt 94f05cf1b9e693500867fb9caddfbe74885fafbd、lifecycle 99bfdf642d3bc558c1a9a10f114ab65811ebfb75、Joseph 980b271a96e482b1ef4a69fb4f44b1f5dd433374、visual Jacobian 286f4d6249056a425df98d352e53a33009555465）。g++ Debian 14.2.0 C++11 -O2 -Wall -Wextra -Werror -ffp-contract=off およびASan/UBSan -O1 -no-pie PASS。seed76001。300組×17経路=5100合成pair：accepted300、skipped3000、invalidated1200、unmatched300、invariant300。rank1..3、非単位D、C=I、合成PSD P、10ms遅延、gate、異常QR、rank、angle/bias上限、期限、bank/epoch関連ticket照合、revision wrap、重複回収を検証（epochそのものを変更する試験は未追加）。補正後P選択は実Joseph出力に対して全要素一致、棄却ではpriorの対応要素と一致。double三角関数を用いた独立nominal注入参照＋0.499radの300追加試験、最大q成分絶対差1.24764275e-7。姿勢推定の実誤差ではない。今回のP参照は同じ既存Josephを使用しており、独立したKF全体参照や物理F/Qによる連続clone生成との交互試験ではない。試験された新ソースblob header 764901845e0f00127e799d2aa50343af850a3433 / test 2f437a35398c52d5feef52e63a19a781d4e116e1。

## 資源評価
PC sizeof snapshot128B (ticket56+D/C72)、nominal60B (q3+bias)、lifecycle104B、scratch2016B/result628Bは既存Joseph部品。局所主要領域next104+candidate60+rows88=252B（実stack peakではない）。追加Pバックアップ/画像バッファ0B、動的確保なし。成功時のみ既存result Pから576Bコピー後、昇格45要素コピーとinactive63要素clear。注入3回の多項式部分は合計18 MAC相当、Hamilton積・sqrt/正規化・検査別。nominal Exp部分のみ三角関数なし（Joseph resetには存在）。wrapper追加2000cycle/観測と仮定すれば240MHz片core 8.33us、10/30Hzで2core全体0.00417/0.0125%。H/Joseph/IMU/画像/同期・OS除外、実測なし。

## 次回
実075の伝播と076の補正を連続交互実行、実clone生成とsnapshotのD/C構築、seed/再seed/resetの一体owner、時系列のPSD/gauge/NEES、worker回収・bank寿命を接続。C!=Iの統合、画像時刻分割・重力観測・実機CPU/RAM/精度未検証。今回新CI追加、結果未確認。基本方針・既存ファームウェア不変。
