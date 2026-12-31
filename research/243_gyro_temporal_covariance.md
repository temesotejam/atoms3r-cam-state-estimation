# 243: 時間方向の共分散事前積分・Q合成と損益条件
2026-12-31 JST / 開始main cb8c64d841b7765d7aba8b8c1952577ab611a92c

## 問い
#070の状態方向blockと#242の増分共用に続き、遅延再伝播で複数IMU区間の共分散をまとめて適用できるか。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#070/#242、clone_atomic_propagation.hpp、clone_block_propagation.hpp、clone_physical_noise.hppを確認。#242 push CI completed/success確認。本番変更なし。

## 数理
右誤差6状態のF=[A B;0 I]、Qは6×6。cloneを含む9/12状態ではFを単位行列で拡張しQの他の要素を0とする。連続する区間1,2は F21=F2 F1, Q21=F2 Q1 F2^T+Q2。したがって A21=A2 A1, B21=A2 B1+B2。P'=F21 P F21^T+Q21。Qを単純加算してはならない。過程雑音が区間間独立、固定した線形化条件、同じ時刻/補間/温度/バイアス、途中の観測更新・clone生成/退役・resetなしが条件。途中の観測はブロック境界で分割する。視覚更新後に名目biasが変わる場合、旧F/Qをそのまま厳密値と扱えない。#242のBと共用可能だがAは丸め差を含むため厳密なFP32同一性を要するなら別保持。ライブPを毎IMU周期で要求するならライブ伝播の省略は不可。

## 合成試験
tests/gyro_temporal_covariance_model.js、seed243。200/1000Hz、dt±20%、各軸±20rad/s、K4/8/16、n6/9/12、各100試験。同一入力に対しFP32逐次、FP32時間block合成、倍精度密行列逐次を比較。F/Qは現行ヘッダの式から生成してFP32格納（係数生成の全演算はFP32でない）。行列伝播は各積・加算をMath.fround、FMAなし。初期PはランダムGram+正対角、sg2=1e-5, sb2=1e-6は仮定値。相対Frobenius誤差、対称性、固定clone領域のbit相当一致、Cholesky正定値を検査。独立した物理Q導出の検証ではない。V8で1800試験・16800 step PASS。Node CLI未実行。

|Hz|K|block P相対最大|逐次P相対最大|合成Q相対最大|単純Q加算相対最大%|逆順block P相対最大%|
|---:|---:|---:|---:|---:|---:|---:|
|200|4|1.4477e-7|1.6318e-7|1.3161e-7|0.123|1.935|
|200|8|1.2493e-7|2.2386e-7|2.4403e-7|0.273|3.030|
|200|16|2.4084e-7|3.3514e-7|3.5366e-7|0.562|13.183|
|1000|4|1.2630e-7|2.0729e-7|1.6918e-7|0.024|0.072|
|1000|8|1.5250e-7|2.5679e-7|2.5268e-7|0.054|0.229|
|1000|16|2.0906e-7|3.8604e-7|3.4321e-7|0.114|0.325|

全条件最大 block P=3.861928371941045e-7, 逐次P=5.824437674916064e-7, Q=3.961834024060219e-7, 単純Q加算=0.0056192743696617834, 逆順P=0.19104652328707883。途中のスカラー観測を最後に移す反例の相対P差=0.018670920935992045。これらは姿勢角誤差ではない。完全相関の特異clone、強条件数、ゼロ雑音、長時間、実履歴連結は未検証。

## 資源の理論試算
#070のP適用は18n+36 MAC、6/9/12状態で144/198/252。1 stepの時間block維持はA/B合成54 MAC+Q伝播144 MAC=198 MAC（既存A/B維持を再利用できれば追加144 MAC）。モデルは密行列でA/B合成するが、ここでは構造を利用した最小主要MACを数える。K8なら1ブロック適用で逐次比7*(18n+36) MACを節約。1kHzで100ms遅延、完全8区間blockが毎回12個再利用可能、視覚10Hzと仮定するとn12で211680 MAC/s節約、維持198000 MAC/s、差13680 MAC/s。n6は120960 MAC/s節約で維持198000 MAC/sに負ける。既存A/B共用時は維持144000 MAC/s、n12差67680 MAC/s、n6差-23040 MAC/s。部分端点・管理・Q生成・検査・コピー・再利用失敗・積算開始最適化は除外。1 MAC=1cycleと仮定した場合n12共用の差は240MHz片コア0.0282%、2コア合計0.0141ポイント、実機CPU測定ではない。Q対称上三角21float=84B/block、厳密なAも保持すると追加36B/block、K8で16 block保持なら追加1920B（管理除外、既存Bは共用）。画像追加0B。毎IMU周期のP更新とは別にcacheを維持する場合のみこの損益比較が適用できる。最初に実際の再伝播頻度と観測間の状態要求を計測すべきである。

## 一次資料
- https://arxiv.org/abs/2605.28279 (Huai, IMU Propagation as Preintegration, 2026-05-27; 公開abstract確認、伝播と事前積分の対応)
- https://arxiv.org/abs/1512.02363 (Forster et al.)
- https://arxiv.org/abs/1711.02508 (Solà)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cb8c64d841b7765d7aba8b8c1952577ab611a92c/include/clone_block_propagation.hpp (blob e2b5dad85a6fd6177472cdb54abe0b1254498877)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cb8c64d841b7765d7aba8b8c1952577ab611a92c/include/clone_physical_noise.hpp (blob e1387be8c55aaa52965a8f0634495f6f805ed977)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cb8c64d841b7765d7aba8b8c1952577ab611a92c/include/clone_atomic_propagation.hpp (blob 3bb552c2ab0adde7c84cdbe80861f9d1aa37fe26)
外部コードの移植なし。CI/ESP32/RTOS/実機未検証。

## 次
#242実atomic D/Fの取得・cache stageと固定bias/温度history一致率、#243特異clone/観測境界の回帰とC++候補、実cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合。基本方針は変更しない。
