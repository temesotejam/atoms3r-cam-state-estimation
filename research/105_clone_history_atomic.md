# 105: gyro履歴とatomic伝播の接続・非可換回転
2026-12-25 JST。開始main 34a59e4d63ce1f999f276e6c902a74de341bc505。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、104、実履歴・atomic・lifecycle・物理Q・CIを確認。104 push CI 24/24 success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51684848507 。

## 問いと原典
撮影時刻で分割したgyro区間を既存の名目姿勢/共分散/時計の原子的伝播へ安全に渡せるか。OpenVINS公式 https://docs.openvins.com/classov__msckf_1_1Propagator.html は両端のIMU補間を説明し、https://docs.openvins.com/propagation_analytical.html は一定測定値を仮定した解析伝播を説明する（2026-12-25確認、上流SHA未固定、外部コードコピーなし）。既存blob: history 22dd06e7ca8d54ab8c1722f2d0e9512c6500f9f9、atomic 3bb552c2ab0adde7c84cdbe80861f9d1aa37fe26。

## 接続
advanceCloneWithHistoryはclockから開始時刻を得る。epoch getterを追加し、clockとhistoryのepoch一致、次元、bias、noiseの基本条件を確認。履歴preflightを再利用し、各区間で既存propagateCloneAtomicに同じ補間gyroを渡す。全範囲のrollbackはしない。欠落は事前棄却、数値失敗は確定prefixを返し、ownerはその時刻を使う。新しい永続状態・画像・Pコピーなし。zero区間は有効な履歴内のno-opであり、q/Pの健全性を新たに保証しない。
C++回帰は3状態次元×101撮影位相、明示区間伝播とのq/P完全一致、epoch不一致、未来時刻、no-op、gap preflightと数値失敗prefixの2条件、計305ケース。CIに追加。ローカルgit DNS失敗につきC++未実行。実機未接続。

## 独立double合成モデル（実行済み）
右積 Rdot=R[omega]x のクォータニオン、線形角速度が直交軸 (rate,0,0) から (0,rate,0) に変化。1区間平均角速度の指数、撮影位置5–95%の2区間指数、1024微小区間参照を比較。512区間との差も確認。各条件19位相、同軸反例なしの検査を含め456 checks PASS。単位deg、最大値。実機精度ではない。
| interval ms | endpoint rate rad/s | 1区間 | 2区間最悪 | 参照512/1024差 |
|---:|---:|---:|---:|---:|
| 5 | 2 | 0.000477464 | 0.000409425 | 1.36603e-9 |
| 5 | 5 | 0.00298413 | 0.00255889 | 8.53762e-9 |
| 5 | 10 | 0.0119362 | 0.0102353 | 3.41490e-8 |
| 5 | 20 | 0.0477400 | 0.0409376 | 1.36573e-7 |
| 10 | 2 | 0.00190985 | 0.00163769 | 5.46410e-9 |
| 10 | 5 | 0.0119362 | 0.0102353 | 3.41490e-8 |
| 10 | 10 | 0.0477400 | 0.0409376 | 1.36573e-7 |
| 10 | 20 | 0.190882 | 0.163690 | 5.45930e-7 |
| 20 | 2 | 0.00763926 | 0.00655068 | 2.18558e-8 |
| 20 | 5 | 0.0477400 | 0.0409376 | 1.36573e-7 |
| 20 | 10 | 0.190882 | 0.163690 | 5.45930e-7 |
| 20 | 20 | 0.762287 | 0.653805 | 0.00000217790 |
平均角速度は成分積分を正しくしてもSO(3)積分を厳密にはしない。分割が異なると姿勢とF/Q/P近似も変わり得る。同軸ではモデル上同一。ここでの参照は収束確認付き数値参照であり厳密真値ではない。一般運動や雑音・バイアス時の統計整合性は未検証。高次coning補正の採用は保留し、名目とF/Qの整合性を維持する。

## 資源
adapter追加永続RAM/画像/動的確保0B（設計）、既存history 400B、atomic scratch 408B（過去ホスト測定）。1区間追加/画像なら200Hz+30Hz=230伝播/s、増分CPU全体1.5*T% (T=1伝播ms)。0.5ms仮定で0.75%、実測でない。最悪15区間のcatch-upは別評価。新規C++のstack/ESP32 ABI・CPU実測未確認。

## 次
105 CIを確認し、撮影通知→owner dispatch→実workerの接続、遅延姿勢から現在への予測、長時間3D NEES/NISと実機負荷を優先。基本方針・既存firmware設定は変更しない。
