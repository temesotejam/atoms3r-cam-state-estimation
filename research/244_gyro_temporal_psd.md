# 244: 時間block共分散の特異clone・弱分散・ゼロ雑音回帰
2026-12-31 JST / 開始main 257d8538942d4ac61fad78a44014035b085af4b9

## 問い
#243は正定値Gram初期値と正雑音のみ。実際のstochastic cloneはコピー直後に完全相関で半正定値（PSD）となり、正定値Choleskyを必須にすると正当な状態を拒否する。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#242/#243、現行clone_atomic_propagation.hpp、clone_block_propagation.hpp、clone_physical_noise.hppを確認。#243 push CI照会0件、成功不明。本番変更なし。

## 試験
tests/gyro_temporal_psd_model.js は#243のFP32模擬伝播/係数生成を再利用。seed244、200/1000Hz、K4/8/16、9/12状態、40反復、弱いGram因子の分散倍率1/1e-4/1e-8、過程雑音倍率0/1e-6/1。6状態GramをFP32格納後に姿勢3成分を正確に複製、12状態は2個同一clone（実ownerが同時刻重複を許可する意味ではない）。独立double密行列逐次参照、double Jacobi固有値（最大対角で正規化）、strict Choleskyを比較。係数生成は純FP32でない。固有値絶対正規化許容値2e-6、相対Frobenius許容1e-5は研究用、実機採用閾値ではない。Jacobiの3固定fixture（負固有値・rank1・ゼロ）も確認。全条件で対称性・固定clone/bias-clone領域一致を確認。V8で実行、Node CLI未実行。

## 結果
- count: 4320
- steps: 40320
- strictInitialReject: 4282
- strictBlockReject: 3540
- strictSeqReject: 3512
- negBlock: 3351
- negSeq: 3328
- negQ: 0
- minBlock: -2.507697217205616e-7
- minSeq: -0.0000012062064559203055
- minQ: 0
- maxBlock: 3.4073868258902915e-7
- maxSeq: 4.957730165070013e-7
- maxQ: 4.370354906324682e-7
minBlock/minSeq/minQは最大対角で正規化した最小固有値の全条件最小（0以下のみ集計）。negは僅かな負も数える。strictは正定値Cholesky失敗数であり、PSD許容試験の失敗数ではない。上記許容内全PASS。丸め誤差で厳密PSDからずれる場合がある。小さい負固有値を無条件に無視してよいという意味ではない。正の対角だけではPSDは保証されない（[[1,2],[2,1]]の固有値-1,3）。現行propagateCloneBlocksもPSDを入力前提としており、対角/対称性/有限性の検査のみ。したがってstrict Choleskyへの置換も、任意の対角jitter追加も採用しない。

## 資源と判断
#243のblock構造/演算量（9状態198、12状態252主要MAC/適用）を変更しない。今回の固有値検査はホスト診断専用。密な12x12 FP64作業行列だけで1152B、FP32なら576B（理論、stackやその他除外）。Jacobiは最大非対角探索を各反復で66比較、回転更新はO(n)、反復上限14400というホスト上限であり実時間の保証なし。毎IMU周期へ導入しない（追加本番RAM/画像バッファ0B、CPU追加0、研究コードのみ）。強条件数では相対Frobenius小でも弱方向の分散を失うため、弱方向の観測innovationとrankの評価を別途行う。C++候補では現行不変契約と独立double参照を優先、必要に応じ平方根/因子化を別研究として比較。

## 一次資料
- https://authors.library.caltech.edu/records/enrkd-zam24 (Roumeliotis/Burdick 2002 stochastic cloning、公開abstract)
- https://docs.openvins.com/classov__msckf_1_1StateHelper.html (clone augmentation)
- https://arxiv.org/abs/2605.28279 (Huai 2026-05-27, 公開abstract)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/257d8538942d4ac61fad78a44014035b085af4b9/include/clone_block_propagation.hpp (blob e2b5dad85a6fd6177472cdb54abe0b1254498877)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/257d8538942d4ac61fad78a44014035b085af4b9/tests/gyro_temporal_covariance_model.js (blob c121a22e8b005161eb140fc37529b526516046b7)
外部コードコピーなし。純FP32 C++、途中観測/reset・実owner/RTOS/CI/target/実機未検証。

## 次
#242 atomic D/Fの取得とcache確定、#243/#244のC++実装・弱方向innovation・観測/clone境界、cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合。基本方針を変更しない。
