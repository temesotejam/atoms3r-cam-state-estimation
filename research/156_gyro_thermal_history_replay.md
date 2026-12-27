# 156: 温度補正履歴のZOH区間と遅延replayの整合性

2026-12-27 JST。開始main 8244d89c006815089692c40b025f248238b261d5。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、155/127/104、実include/clone_gyro_history.hpp (blob cfaa07070c1a7eaca8fa969a060c884228782940) を確認。基本方針・本番・CI変更なし。

## 問い
温度を10Hz、gyroを200Hz以上で更新する場合、遅延画像のreplayに現在温度を流用してよいか。また既存の線形補間に温度補正済み端点をそのまま渡せるか。現行履歴は16点、raw相当rateの線形区間平均、二巡preflight、epoch、断絶を管理する。温度補正ZOHの段差を補間してしまうと、オンラインとreplayの離散モデルが一致しない。

## 契約案
- 温度読出し受理後、最初のgyro標本境界から補正を有効にする（過去へ遡及しない）。各区間 [t_i,t_{i+1}) に左端の温度補正ベクトル bT_i を凍結し、raw rateのみ線形補間。残差biasはreplay anchorの値から引く。画像側と公開専用replayで同じ規則を使用する。異なる残差biasへの更新は意図的再線形化であり、過去の温度を置換しない。
- 部分区間の平均 w=(1-alpha)raw_i+alpha raw_{i+1}-bT_i-b_r。alphaは部分区間の中点比。既存C++の時刻差処理を維持する候補。非可換回転について既存離散指数積分の整合性のみを検証し、連続時間厳密積分とはしない。
- 校正モデル変更時だけ b_r_new=b_r_old+bT_old-bT_new により総biasを維持。温度の通常更新時はrebaseしない。校正変更はowner境界でquiesceし、新epoch、旧ticket破棄、履歴再seedを行う案。旧区間を跨ぐ画像・replayは禁止。共分散の変換と再seed品質は別途。
- 温度欠測はgyro欠測とは区別する。最終正常補正を保持しながらstale品質を伝播し、通常品質の観測として再利用しない。実gyro欠落、非有限値、異epochは棄却。温度の有効期限を跨ぐ区間は厳密な品質判定に期限情報が必要（今回の標本単位freshモデルは近似）。初回温度未取得時のfallback、stale時の上限、同時欠測後の復旧は未実装。温度取得時刻と生成時刻も区別する。

## 合成試験
tests/gyro_thermal_history_replay_model.js をV8で実行、2400条件・8273 checks PASS。Node CLI未実行。再現: node tests/gyro_thermal_history_replay_model.js
200/400/1000Hz、15区間、部分始終端、内部1回の温度段差、各400試行、seed 0x156acafe。raw各軸±8rad/s、残差bias±0.05rad/s、温度係数 [.02,-.01,.015]deg/s/K。0.05Kは小段差の例、5Kは欠測後復旧等を模したストレス条件で実温度変化の観測結果ではない。真値はraw線形区間積分の解析式を使う同一離散SO(3)指数積分。実姿勢精度ではなく履歴表現間の差。最新温度方式は過去すべてに終端温度を適用する反例。遅延は最大15区間（75/37.5/15ms）。

| Hz | 温度段差 K | ZOH最大差 deg | 補正端点線形 RMSE deg | 最新温度 RMSE deg | 最新温度最大 deg |
|---:|---:|---:|---:|---:|---:|
| 200 | 0.05 | 4.91e-15 | 0.0000033 | 0.0000546 | 0.0000936 |
| 200 | 5 | 4.90e-15 | 0.0003323 | 0.0055330 | 0.0094140 |
| 400 | 0.05 | 2.71e-15 | 0.0000017 | 0.0000274 | 0.0000471 |
| 400 | 5 | 2.60e-15 | 0.0001663 | 0.0027605 | 0.0047062 |
| 1000 | 0.05 | 9.69e-16 | 0.0000007 | 0.0000105 | 0.0000188 |
| 1000 | 5 | 8.48e-16 | 0.0000658 | 0.0010627 | 0.0018796 |

差の上界は各区間の補正差norm×区間長の和（SO(3)測地距離の三角不等式）。全2400試行で双方の上界を検査。単一完全区間を温度段差が終端に跨ぐ場合、補正端点線形の角度差上界=||delta bT||*dt/2。温度段差が通常小さいため影響は小さいが、現在温度の再適用と異epoch混用の設計上の不整合は避ける。1000回のrebase代数検査、73件の抽象preflight検査（epoch/gap/nonfinite/stale/範囲）。実C++の実行や長時間融合試験ではない。

## 資源
既存16×24B＋管理16B=400B (104 PC sizeof)。各標本に温度補正3 floatとfresh metadataを追加すると、仮に8B alignmentで40B/sampleなら+256B、合計656B。係数をepoch固定し、温度差floatのみ保持する案なら32B/sampleと仮定して+128B、合計528B。ただし補正3軸の乗算がreplayごとに必要。温度期限や生成時刻を個別に追加する場合は別予算。ESP32 ABI未測定。既存raw履歴に温度補正を保持する方式は追加画像0B、動的確保不要の設計候補。二巡preflight含め最大30区間評価×200Hz=6000評価/s、追加30cycles/評価を仮定すると240MHz×2の全体CPU 0.0375%、片core 0.075%。基準replay・OS・通信・三角関数・実負荷は含まない。16点のcoverage制約は変えない。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)
- https://docs.openvins.com/classov__msckf_1_1Propagator.html (時刻境界の線形補間、上流SHA未固定)
- https://arxiv.org/abs/1512.02363 (ForsterらのSO(3) preintegrationとbias補正。今回のZOH契約は独自案)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8244d89c006815089692c40b025f248238b261d5/include/clone_gyro_history.hpp (実履歴)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8244d89c006815089692c40b025f248238b261d5/research/155_gyro_thermal_residual_fusion.md

## 次
実C++履歴に温度区間補正を接続する独立adapter、fresh期限の区間境界、校正epoch切替のowner/worker/ticket整合性、温度/視覚同時欠測の長時間3D評価、同一C++比較。実機、実画像、温度特性、ABI/時間、CIは未検証。採用未確定。
