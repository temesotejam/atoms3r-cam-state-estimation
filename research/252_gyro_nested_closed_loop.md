# 252: 真値から生成した相対回転残差とジャイロbias feedback
2027-01-01 JST / 開始main e6ad401061c287dd8545a55a6ed8f732db220bab

## 問い
#251の人工イノベーションを真値と推定相対回転から再計算し、推定biasを名目角速度へフィードバックすると、遅延観測の連続融合でドリフトを低減できるか。基本4文書・進捗索引・#251文書/コード・現行Joseph header (blob 3ce19512317ee7b150ca07fc89416361656a25ee) 確認。#251 push workflow検索0件、CI未確認。

## 方法（合成ホスト）
tests/gyro_nested_closed_loop.js は#251の行列/clone/Joseph/reset/promotionを再利用。Rをworld-to-bodyとし、Ctrue=R_obs R_ref^T、測定Z=Exp(-eps) Ctrue、各方式の白色化残差 -Log(Z C_est^T)/sigma、Hは相対誤差dにI/sigma。推定biasを名目gyroから減算、採用時に現在姿勢とbiasを注入。200/1000Hz、0/10/40ms、静止/3D時変角速度、10Hz視覚、60観測/条件、固定bias [0.04,-0.025,0.018] rad/s、gyro雑音密度0.001、画像相対回転雑音0.003rad/軸、決定的LCG+Box-Muller seed=123456+spin+17*lagMs。19frame周期で外れ値、23frame周期で無効。NIS>9、絶対注入上限0.15rad。純IMU基準は同じgyro、初期姿勢一致、bias未補償。比較は入れ子FP64、入れ子FP32模擬、絶対座標FP64。名目回転・係数はdouble、Qは簡略モデル。参照更新は3方式の採否一致を検査。初回試作では絶対座標初期Pの変換を欠いて採否不一致となったため、最終版ではtoAbs(I)で初期相関を一致させた。真値への共通右回転に対する相対測定の不変性も検査（推定器全体のgauge/NEES検証ではない）。

## 結果（V8実行）
```json
{
  "sequences": 12,
  "frames": 720,
  "steps": 43200,
  "accept": 628,
  "nis": 56,
  "invalid": 36,
  "limit": 0,
  "decisionMismatch": 0,
  "maxBiasDifference": 4.280473976695125e-7,
  "maxNominalDifferenceDeg": 0.000030301287643354024,
  "maxRelativeLocalFP32": 0.00008967717612109098,
  "maxReferenceMismatch": 1.8412030066461584e-13,
  "maxGaugeResidualDifference": 9.708502020307322e-16,
  "zeroLag": 207,
  "zeroLagLost": 0,
  "vision2": 6285.20354461368,
  "imu2": 62907.5692564551,
  "bias2": 0.00039623101009222814,
  "initialBiasNorm": 0.05048762224545735,
  "byCondition": [
    {
      "hz": 200,
      "lagMs": 0,
      "spin": 0,
      "accept": 53,
      "visionRMSEDeg": 0.7273911903412219,
      "imuRMSEDeg": 10.019708095755323,
      "finalBiasError": 0.002586829107460064
    },
    {
      "hz": 200,
      "lagMs": 0,
      "spin": 1,
      "accept": 52,
      "visionRMSEDeg": 0.9985354228048123,
      "imuRMSEDeg": 8.472645586554204,
      "finalBiasError": 0.004152779213759073
    },
    {
      "hz": 200,
      "lagMs": 10,
      "spin": 0,
      "accept": 52,
      "visionRMSEDeg": 0.8592058828204128,
      "imuRMSEDeg": 10.091857421210666,
      "finalBiasError": 0.0025393836264165593
    },
    {
      "hz": 200,
      "lagMs": 10,
      "spin": 1,
      "accept": 54,
      "visionRMSEDeg": 1.8156621410553915,
      "imuRMSEDeg": 8.386671580100936,
      "finalBiasError": 0.004021463357365148
    },
    {
      "hz": 200,
      "lagMs": 40,
      "spin": 0,
      "accept": 54,
      "visionRMSEDeg": 7.550004127773319,
      "imuRMSEDeg": 10.279942520244143,
      "finalBiasError": 0.0035306652524824955
    },
    {
      "hz": 200,
      "lagMs": 40,
      "spin": 1,
      "accept": 52,
      "visionRMSEDeg": 2.1149357952588663,
      "imuRMSEDeg": 8.570893430242016,
      "finalBiasError": 0.006979229626417506
    },
    {
      "hz": 1000,
      "lagMs": 0,
      "spin": 0,
      "accept": 51,
      "visionRMSEDeg": 1.9534948529185665,
      "imuRMSEDeg": 10.106138239462464,
      "finalBiasError": 0.00905332153388113
    },
    {
      "hz": 1000,
      "lagMs": 0,
      "spin": 1,
      "accept": 51,
      "visionRMSEDeg": 0.9361244095625676,
      "imuRMSEDeg": 8.511636742297435,
      "finalBiasError": 0.003920440787393139
    },
    {
      "hz": 1000,
      "lagMs": 10,
      "spin": 0,
      "accept": 54,
      "visionRMSEDeg": 0.9278816433085819,
      "imuRMSEDeg": 10.154128417493762,
      "finalBiasError": 0.0033637141763493508
    },
    {
      "hz": 1000,
      "lagMs": 10,
      "spin": 1,
      "accept": 51,
      "visionRMSEDeg": 1.346837979041825,
      "imuRMSEDeg": 8.457927394614428,
      "finalBiasError": 0.0042160060466725595
    },
    {
      "hz": 1000,
      "lagMs": 40,
      "spin": 0,
      "accept": 51,
      "visionRMSEDeg": 3.328066406368206,
      "imuRMSEDeg": 10.164245394974559,
      "finalBiasError": 0.011387280029514207
    },
    {
      "hz": 1000,
      "lagMs": 40,
      "spin": 1,
      "accept": 53,
      "visionRMSEDeg": 4.390148975526492,
      "imuRMSEDeg": 8.510182189867491,
      "finalBiasError": 0.005692623010799513
    }
  ],
  "visionRMSEDeg": 2.954564158639815,
  "imuRMSEDeg": 9.347278960601248,
  "finalBiasRMSE": 0.005746237972884434
}
```
全assert PASS。姿勢RMSEは60時点×12条件の未整列・初期姿勢一致の角度誤差。実画像の精度、絶対方位の可観測性、一般的なVIO性能ではない。純IMU比較は未補償の一定biasを含む有利な合成条件であり、校正済みIMUや他方式との公平な優劣を示さない。bias最終RMSEはベクトルノルムの条件間二乗平均平方根。新規コードblob 0bf2daccec8f384962efd0ce8712b3abf6a47b74。

## 資源（理論）
名目gyroのbias減算3 scalar sub/IMU標本（1kHzで3000 sub/s）、bias注入3 add/採用観測。既存bias状態を共有できれば追加永続RAM 0B、専用なら12B。12状態共分散576B、9状態324Bは#251と同じ。追加画像0B。1 scalar subを仮に10cycleとした場合は1kHzで30000cycle/s、240MHz両コア合計の0.00625%（当該項のみ）。Log、観測生成・校正、回転・Joseph/reset、memory/OS費用は含まない。ESP32時間未測定。真値生成はホストのみ。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà、右誤差、gyro bias、注入)
- https://docs.openvins.com/eval-metrics.html (評価指標)
- https://docs.m5stack.com/ja/core/AtomS3R-CAM (240MHz dual core)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e6ad401061c287dd8545a55a6ed8f732db220bab/tests/gyro_nested_sequence_3d_finite.js (再利用元 blob 321f0a6dfc13bec75a93e12463423b0315097a0e)
外部コード移植なし。

## 次
重力観測と全体gauge/NEESのMonte Carlo検査、実画像相対回転・同期、純FP32 C++・target cycle/WCET、#242 atomic D/F・#243/#244 C++、bank owner/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合。Node CLI・新CI・実機未検証。本番・基本方針・CI変更なし。
