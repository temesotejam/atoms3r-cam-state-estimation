# 138: 長時間雑音付き実clone EKF回帰と140ms参照間隔制約

2026-12-26 JST。開始main 99bf4785f51ef2990159bc791d29cf6c005b2ff9。README/AGENTS/PROJECT_POLICY/TINY_NN/研究索引、081/084/137、既存3D回帰、実lifecycle/atomic propagation/visual commit、CIを確認。137のテストcommit a9598379df6f107c37258a60512486d2c75d0c39 のrun https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51920470315 は24/24 jobs success。137のJSモデルは既存CIに登録されていないのでこのCI成功をその実行成功とは扱わない。

## 新知見: 5Hz補正の前に参照寿命を確認する
実 include/clone_lifecycle.hpp は begin() で refStampとの差が140000us以下かつ同一calの場合のみpair、それ以外はseedとする。5Hz=200msはこれを超え、定周期にすると全撮影がseedで更新ゼロ。10Hz=100ms、20Hz=50msは許容。理論上最低1/.14=7.143Hz、余裕を含む実用値は別。前回137の5Hz bias-only候補はこのlifecycleとは別経路であり結果の否定ではない。5Hz処理の採用には参照寿命・追跡範囲・時刻/履歴・画像lease・欠測耐性を再設計する必要がある。上限を勝手に変更しない。V8理想スケジュール検査: 200Hz格子内の全位相を走査、36000 capture、[{"hz":5,"pairMin":0,"pairMax":0,"seed":300},{"hz":10,"pairMin":599,"pairMax":599,"seed":1},{"hz":20,"pairMin":1199,"pairMax":1199,"seed":1}]。実C++ lifecycleの実行ではない。

## 実C++回帰の追加（今回未コンパイル・未実行）
新 tests/clone_long_noise_host.cpp は既存 tests/clone_3d_gauge_host.cpp (blob e33b4c071f729b4e7120ea4ed313c5347e22f3e0) の姿勢・残差・P検査helperを継承。実propagateCloneAtomic/finishClonePairAtomic/CloneLifecycleを呼び、真値とgyro-only基準（同じ実cloneNominalCandidate、bias=0）を同じ入力で比較。重力/磁気なし、既知初期姿勢、非単位camera外部回転、200Hz×60s×8 seed×3周期=288000評価step (+各2stepの最終完了)。gyro各軸SD .015 rad/s、初期bias SD .012 rad/s、bias RW SD sqrt(1e-7) rad/s/sqrt(s)、画像pair右回転雑音 .25deg/軸、独立近似Gaussian（12一様和、固定xorshift32）、画像10ms遅延。Q gyro density=.015²*.005、bias density=1e-7。真値biasは区間始めに離散RW、連続モデルQと厳密同一ではない。画像白色化1/sigma、固定gate=30、maxAngle=.5rad、maxBiasDelta=1rad/s。画像ノイズは独立pair、共有frame相関なし。回転観測のみ、並進なし、初期姿勢誤差なし。基準は137の重力PIではないため数値の直接比較不可。毎20step P対称/有限/非負対角/非活性零/jitter Cholesky検査。画像数収支、5Hz全seed・gyro基準一致、全周期gyro共通をassert。姿勢trajectory/final/max、bias final、採用/skip数を出力する。改善率を合格条件にせず結果を先に測る。絶対方位保証なし。CI hostに登録。今回ローカルgitはDNS解決不能、実ヘッダでのコンパイル・実行結果はまだ取得していない。

## 計算資源（設計・理論のみ）
本変更はhost回帰のみ、本番追加RAM/CPU/画像buffer 0。既存12×12 float共分散576B（9×9有効時も固定容量）。5/10/20Hzの画像処理予算は固定1ms/回の仮定で片core 0.5/1/2%、2core全体0.25/0.5/1%。実追跡・QR・更新・通信の時間は未測定。5Hzではseed処理コストが残るが視覚更新なし。5Hzの視覚処理を有用にするには、現行契約の下で10Hz取得/追跡と5Hz更新を分ける方式も検討（情報の相関と未使用pair、参照昇格の扱いが必要）。

## 原典
- M5Stack公称仕様 https://docs.m5stack.com/ja/core/AtomS3R-CAM
- Forster et al., On-Manifold Preintegration, 原著抄録 https://arxiv.org/abs/1512.02363 （雑音・bias補正の背景、実装移植ではない）
- OpenVINS評価指標 https://docs.openvins.com/eval-metrics.html （RMSEとNEESの区別）
- 既存lifecycle https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/99bf4785f51ef2990159bc791d29cf6c005b2ff9/include/clone_lifecycle.hpp

次: 新host CIの出力・失敗確認、同一センサの重力PI基準/軽量bias-only候補との公平な比較、共有frame相関・並進外乱・画像遅延の段階追加。実機未接続、CPU時間・実画像・本番統合未検証。基本方針、firmware、140ms上限は変更しない。
