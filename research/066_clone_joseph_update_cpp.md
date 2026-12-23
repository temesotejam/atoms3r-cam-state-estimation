# 066: 固定容量C++12状態Joseph更新と右誤差reset
2026-12-23 JST。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、061/065、既存CIをmainから確認。開始時点の索引は065まで。065のテストcommit 45990aaafaefcd313a851576358a78fbff5f3885 のpush CI run 51284407493 はsuccess（https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51284407493）。実機未接続。

## 問い・原典
12状態の観測更新を固定容量C++11に移植し、特異なclone共分散を許容しながら、棄却で出力を変更せずに処理できるか。原典: https://arxiv.org/abs/1711.02508 、著者所属機関の記録 https://www.iri.upc.edu/publications/show/1773 （Solà、局所誤差、Joseph、SO(3)右Jacobian）。ハード仕様 https://docs.m5stack.com/ja/core/AtomS3R-CAM 。外部コード移植なし。座標系は061/065に従う。

## 実装
include/clone_joseph_update.hpp: 状態順 current/bias/reference/observation 各3。Pは対称PSDを呼出側の契約とし、完全相関による特異性は許容する。Hは参照/観測の6列だけを格納、rank1..3、白色化R=I。U=P H^T、S=H U+I、3x3以下のCholesky solve、NIS判定、dx、Joseph、3姿勢の厳密右Jacobianによる交差共分散resetを実装。小角係数はt^2<.01でTaylor級数。密なreset行列を作らず3x3ブロック左右積、作業行列を再利用する。動的確保なし。閾値は呼出側指定、試験NIS=12、角度上限=.3radは暫定であり実画像向け確定値ではない。非有限、非対称P、負対角、rank外、因子失敗、角度超過等を棄却し、outは成功時のみ書き込む。scratchは棄却でも変化する。出力は補正候補であって、姿勢・bias・Pのatomic commitや時刻/世代チェックは呼出側の未実装責務。対称性/対角チェックはPSD保証ではなく、入力PSDを完全に検査しない。bias補正上限と校正された観測雑音も今後の課題。

## ホスト検証
tests/clone_joseph_update_host.cpp、seed66001、rank1..3各300件、非対角のSPD共分散、一般密6列H（スケール30/300）、単位白色化雑音を生成。独立double逐次スカラーKF（innovationを逐次更新、固定線形化）＋double右Jacobianを基準に比較。実g++ C++11 -O2 -Wall -Wextra -Werror -ffp-contract=off で900ケースPASS。ASan/UBSan (-O1)もPASS。同一試験の結果:
- reset後Pの最大要素差/参照P最大絶対要素: 最大3.94500056e-7 (0.0000394500056%)。
- dx成分の最大絶対差4.18722298e-10（姿勢radとbias rad/sを含むため姿勢精度ではない）。
- 900件の強いinnovation棄却時out byte一致、完全相関cloneでdx=0かつP一致、H=10000の強観測で分散約1e-8を維持、角度超過・rank0・NaN棄却。
- 一般密Hは非自明な観測行を試すが、物理的な非単位D,CからHを構築する統合試験ではない。大角reset、PSD固有値の独立検査、NEES、時系列・非線形・実画像、ESP32実行は未確認。
ホスト実行ファイルとGitHub上のblobを照合済み: header 980b271a96e482b1ef4a69fb4f44b1f5dd433374、test e1134b1fe4deaba0ed0b1d393ffe4d4e899555cc。CIに回帰試験を追加。新CI run 51295790764 は確認時queued (https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51295790764)。

## 資源
ホストsizeof: prior 576B、scratch 2016B、out 628B、合計3220B（入力H72B、z12B、局所行列、ABI/stack別）。画像追加0B。rank3の主要積の項数概算: U216、対称S72、KH216、AP1728、対称APA^T1872、KK^T234、reset左432/右468、計5238積項（対称平均、solve、dx、NIS、三角関数、分岐・メモリ費用別）。1観測10万cycleと仮定すると240MHz片コア0.417ms、10Hzで2コア合計0.208%、30Hzで0.625%。実機負荷ではない。高周期IMU伝播は別。

## 次回
時刻付きcloneの生成/消費/参照昇格の固定容量状態遷移を設計し、同時刻完全相関clone、epoch/世代/期限/線形化不一致と棄却を検証する。必要に応じてD,CからのH生成のC++統合試験、PSD検証と大角reset回帰、高周期共分散伝播のブロック化。既存ファームウェア・基本方針は変更なし。
