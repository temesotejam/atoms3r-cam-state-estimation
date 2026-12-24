# 090: 実Joseph snapshot・物理軸復元・時間相関診断のtest-only接続
2026-12-24 JST。開始main 52c1bd4586bea373e9b0368c670ec8d547a44fa8。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、087/089、実Joseph・visual Jacobian/commit・lifecycle・Lag・axesヘッダ・CIを確認。089 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51543905839 はjobs APIで22/22成功。
## 問い
同一ticketに対応した実ゲート前S,zとBを復元器に渡し、欠測・ゲート棄却・rank不足・期限切れを区別して時系列診断できるか。原典: OpenVINS https://docs.openvins.com/update-compress.html 、https://docs.openvins.com/update-null.html （白色化された圧縮観測の背景）、NIST https://www.itl.nist.gov/div898/handbook/eda/section3/eda35c.htm （自己相関の背景）。外部コードのコピーなし、原典commit未固定。
## 実装
tests/clone_innovation_pipeline_host.cpp（blob 4d9572a6ee11d8c87f7f7fa12d9f174a66209f01）。084同様に単一翻訳単位のtest seamで実finishClonePairAtomicのJoseph呼び出しを診断付きへ切替。毎回診断なしの同一prior/H/zとのstatus・accepted dx/P/NIS一致をassert。実lifecycleの照合・棄却・参照昇格を残し、各試行前にsnapshotをクリア。同じrowからBをコピー、同じrank/zであることを確認して089を呼び、軸ごとに086 Lagへ入力。gate前後の別集計、欠測はNaNでwatermarkを進めて鎖を切断、seedは鎖切断。別epoch/basisへの切替は明示reset。unmatched結果を先に注入し、正しいticketの処理まで診断を消費しない。revisionはticket照合に使い、各正常更新で集計をリセットしない。frame timestampの一意性はこのfixtureで保証する。実製品にはマクロ方式を使用しない。
## 試験設計（今回未実行）
20 frame、10Hz、結果遅延10ms（frame14は55ms）、uint64時刻は2^54超、対角B=±50で交互符号、rank1をframe10に注入。frame5 usable=false、8 NIS gate=0、12 unmatched先行、14期限超過、17 revision不一致、19 NaN。frame1/15 seed。期待: accepted 13、skip 4、invalidated 1、seed 2、Joseph 14回。事前予測の相関ペア数（欠測と共有時刻の論理計数）:
|軸|ゲート前|採用後|
|---|---:|---:|
|X|9|7|
|Y/Z 各|7|5|
対角Bでの独立scalar正規化参照と、独立double batch Pearson計算に対する誤差判定も追加。上記は期待値であり実行結果ではない。合成固定D/Cと独立な対角P増分を使う配線fixtureで、実際の姿勢による幾何・運動・IMU物理Q・雑音相関の忠実なシミュレーションではない。
## 資源（設計試算）
086のホストsizeof 56B/軸×3=168B（pre/post同時なら336B）、089のsnapshot込み主要作業領域156〜168B、同一rowからBを複製する場合36B。主要領域は単一集計360〜372B、二重集計528〜540B。owner metadata/stack/padding別、画像バッファ追加0。089の最大主要乗算162/画像＋Lag 5×3/画像で30Hz 5310主要乗算相当/s、pre/postでは5760/s。10cycles/演算仮定、240MHz×2全体比0.01106%/0.012%、除算・平方根・時刻/コピー・ログ等を除く。実機測定ではない。テスト内のbaselineScratch/Batch等は検証専用で製品予算に含めない。公式 https://docs.m5stack.com/en/core/AtomS3R-CAM 。
## 未確認と次
ローカルGitは今回もDNS解決不能、GitHub連携で保存。新C++試験はCI登録済みだが実行結果未確認。既存ファームウェア/基本方針不変。次はCI確認・必要なら修正、test seamなしの単一owner診断出力設計（同一ticket/B/実HとSの契約）、長時間雑音付き3D NEES/NIS、画像workerとの接続。相関値をR推定や独立性の保証とみなさない。実画像・実機は未検証。
