# 088: 実Joseph更新からのゲート前innovation snapshot
2026-12-24 JST。開始main 199f2da6d6cb317676a88661ed23d7221c3b2388。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、087、実Joseph/visual commit/既存host回帰を確認。087 push CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51525333301 はjobs APIで22/22成功（087のJS自体はCI未追加）。
## 問い
同じ更新の実際の対称S=I+HPH^Tと残差zを、Choleskyで破壊する前・NISゲートで棄却する前に、二重計算なしで取得できるか。原典 https://docs.openvins.com/update-compress.html と https://docs.openvins.com/update-null.html を再確認。実コードの規約を優先する。外部コードのコピーなし。
## 実装
既存cloneJosephUpdateの引数・関数型を維持し、同じ実装をcloneJosephUpdateWithDiagnostic(..., CloneInnovationSnapshot*)へ委譲。nullなら診断への書込なし。非nullなら呼び出し開始時にsnapshotを初期化、既存の対称S形成の各要素をCholeskyの減算前に保存、有限非負NIS確認後にz,nis,rankを確定する。rank=0は無効であり、失敗途中のSは読まない。innovation/correctionLimitでも有効なpre-gate snapshotを残す。後段の数値異常でも前段が成立していれば残るため、採否とsnapshot有効性は別に扱う。outは従来どおりaccepted以外で不変。診断出力は別オブジェクト・single owner・非aliasを前提とする。既存のvisual commit呼び出し、firmware設定、基本方針は変更なし。Sは既存Hに基づくため将来射影Hを使うときも同一HのSとなる。
## 回帰（今回追加、実行未確認）
既存900条件のhost C++11試験にnull経路と診断経路の出力完全一致、独立doubleの密なS計算との比較、rank1/2/3の無効行ゼロ、NIS棄却時のout不変とsnapshot有効、correctionLimit、invalid rank、Cholesky失敗の検査を追加。scaled S errorの閾値2e-6は暫定。既存CIは同ファイルを実行するのでworkflow変更なし。ローカルgitはgithub.com DNS解決不能、今回C++コンパイル・実行は未確認。数値は試験設計であり結果ではない。
## 資源
float 9+3+1、unsigned 1（4B仮定）=56Bのcaller保持領域。追加画像バッファ0B、S形成の追加MAC 0、対称Sの書込最大9 float/画像、z 3 floatとnis/rankの確定、初期化56B。30Hzでは明示書込の上限は概算3360B/s（初期化56+S36+z12+nis4+rank4=112B/回、コンパイラ・実際のメモリバス転送とは別）。null経路の分岐はinline最適化で除去される可能性があるがターゲット未測定。公式 https://docs.m5stack.com/en/core/AtomS3R-CAM の240MHzデュアルコア。追加CPU実時間は未測定、MACゼロをCPUゼロと混同しない。
## 次
CIの新規回帰確認。FP32のB^T w=aをGramなしの再直交化QRまたはGivensで解き、部分rank/弱軸・残差・増幅の棄却を独立doubleと比較。その後同じsnapshotで086 Lagへのtest-only接続、ticket/epoch/物理軸モード照合、長時間雑音付き3D NEES/NIS、実画像worker接続。今回既存の実機経路に診断は有効化していない。実機未接続。
