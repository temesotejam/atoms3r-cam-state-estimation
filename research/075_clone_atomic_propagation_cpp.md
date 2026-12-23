# 075: 固定容量C++ nominal/物理F/Q/P/時計の一体伝播
2026-12-24 JST。開始main 166b11ad07a7ffc1982a66b49ffeb012b0daf645。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗、074、既存tilt/lifecycle/physical noise/block/Joseph、CIを確認。074 CI run 51392825921 の22 jobs全success。実機未接続。

## 問いと実装
074の単一owner契約を実際の071/073 C++部品で実現できるか。Solà https://arxiv.org/abs/1711.02508 の局所右誤差、OpenVINS https://docs.openvins.com/propagation_analytical.html の一定入力下の平均・共分散伝播（座標規約は異なる）、M5Stack https://docs.m5stack.com/ja/core/AtomS3R-CAM を再確認。上流SHA未固定、外部コード移植なし。
include/clone_atomic_propagation.hpp: q maps IMU->world、gyro/bias rad/s、時間は単調uint64 us、連続雑音密度二乗SI。既存CloneLifecycleに読み取り専用time()を追加し、別時刻を持たない。呼出側は実gyroが区間全体を覆うことを確認し、start==clock.time()を要求。20ms、1rad、q norm² 0.99〜1.01の暫定上限。時刻0は未anchorとして拒否。候補qを多項式Expで計算後、同じomega/dtで実F/Q/Pを呼ぶ。Pの全検査成功後にqとclockを更新。advanceの唯一の棄却条件（逆行）は事前検査済みなので単一owner契約下では失敗しない。q/P/clockは失敗時不変、scratchは不変保証なし。別taskの並行読み書き・割込中断・publishはこのAPIの保証外。callerがn、clone平均、bias、reset、欠測時の無効化を管理。連続するが実測のない区間を推測で埋めない。
 
## ホスト試験
g++ Debian 14.2.0、C++11、O2、Wall Wextra Werror、ffp-contract=off。ASan/UBSan (O1) もPASS。git cloneはDNS失敗したため、GitHub接続から取得した5つの実ヘッダを転記して元のblob SHAと全件一致確認（clone_joseph_update 980b271a96e482b1ef4a69fb4f44b1f5dd433374、clone_block_propagation e2b5dad85a6fd6177472cdb54abe0b1254498877、clone_physical_noise e1387be8c55aaa52965a8f0634495f6f805ed977、clone_lifecycle 448493e745beb3f12c6ea451cd2b57d8169610f2、tilt 94f05cf1b9e693500867fb9caddfbe74885fafbd）。lifecycleはgetterのみ追加。最小代替ヘッダは使用せず。
6/9/12状態各3000 step、1/2.5/5/20ms、非ゼロbias、完全相関clone、2^54以上の時刻、811棄却（非有限、時刻不整合、過大回転、負雑音、次元、後段overflowを含む）のq/P/clock不変を確認。独立double三角関数q参照最大3.46220392e-6 rad (0.0001984deg)、同一FP32 F/Qを用いたdouble密行列P伝播との最大Frobenius相対差5.06567772e-6 (0.0005066%)。F/Q自体の独立比較ではなく071/073の試験を補完。静止60msの解析Q（角度、角度-bias、bias）も一致、実lifecycleの期限50msを超えたseed棄却を確認。数値誤差であって姿勢精度実測ではない。長時間の補正交互回帰・PSD全固有値検査・実機は未検証。

## 資源
host sizeof CloneAtomicScratch=408B (F72+Q144+既存scratch192)、P576B再利用、候補q16B、時刻は既存lifecycleのみ、追加画像0B。局所変数、stack、OS、共有snapshotは別。従来のPバックアップを追加しない。200/400/1000Hzで仮に追加nominal処理2000cyclesなら240MHz 2core合計0.0833/0.1667/0.4167%、片coreは2倍。実測でない、F/Q/Pの計算時間含まず。既存transitionには大角度時の三角関数あり、nominal Exp部分だけ三角関数不要。動的確保なし。
 
## 次回
D/C immutable snapshotと同一線形化revisionでの視覚補正、名目q/bias/clone平均とJoseph結果の一体commit、参照昇格・棄却・非同期worker回収を接続する。実gyroの区間を確定するproducer、画像時刻分割、重力観測、並行task同期、実機診断は後続。基本方針・ファームウェア変更なし。新CIにhost試験を追加、結果未確認。
