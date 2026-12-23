# 070: 高周期IMU共分散のブロック伝播
2026-12-23 JST。開始main bf194fc9b9daccbc24763832e765516bc4bd4332。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、069、clone_joseph_update.hpp、clone_lifecycle.hpp、clone_visual_jacobian.hppを確認。069のpush workflowをcommit SHAで照会したが取得0件（成功とは扱わない）。実機未接続。

## 問い・原典
現在姿勢・gyro bias・固定cloneの6/9/12状態共分散を、cloneの交差共分散を失わず高周期で伝播できるか。OpenVINSの https://docs.openvins.com/propagation と https://docs.openvins.com/propagation_analytical 、Solà https://arxiv.org/abs/1711.02508 の右誤差規約を参照。上流SHA未固定・コード移植なし。公称ハードウェア https://docs.m5stack.com/en/core/AtomS3R-CAM 。

## 数理設計
右誤差 R_true=R Exp(e)、bias誤差 b_true-b_est、一定補正角速度 omega、phi=omega dt。A=Exp(-phi)、B=-dt J_r(phi)。Fの先頭3行は[A B 0]、残りは単位行列。biasと過去姿勢の名目値は伝播中固定。Qは先頭6×6にのみ加える離散過程雑音。W=[A B]P[0:6,:]を旧Pから計算し、P'_theta,theta=W_theta A^T+W_bias B^T+Q_theta,theta、P'_theta,bias=W_bias+Q_theta,bias、P'_theta,clone=W_clone、P'_bias,bias=P_bias,bias+Q_bias,bias。bias-cloneとclone-cloneは不変。対称な上三角を計算してミラーする。6/9/12のactive dimensionを守りinactiveは0のままにする実装が必要。cloneを独立として扱わない。

ゼロ角速度の連続白色雑音密度 qg,qb の1軸厳密離散Qは Qtt=qg dt+qb dt^3/3、Qtb=-qb dt^2/2、Qbb=qb dt。角速度依存のQは別途積分/PSDを保つ近似が必要。今回は遷移係数の計算を含むが、密行列参照も同じA/Bを使うためSO(3)微分の独立検証ではない。試験Qは任意のPSD合成離散行列（Gram）、実際のBMI270ノイズではない。

## ホスト思考実験
tests/clone_block_propagation_model.js、seed 70001。JS Math.froundで各MACと加算をFP32模擬、密な倍精度F P F^T+Qと比較。初期cloneは完全相関。各次元120系列×20ステップ、dt 1–10ms、角速度各軸±10rad/s、局所と累積誤差、対称性、固定cloneブロック、bias-clone、有限性、ランダム方向二次形式、ゼロ角速度A/Bを検査。
結果（今回JSランタイムで実行）:
```json
{
  "steps": 7200,
  "checks": 842419,
  "rows": [
    {
      "n": 6,
      "steps": 2400,
      "maxLocal": 1.926973058448418e-7,
      "maxAccum": 5.690878429344672e-7,
      "maxAbs": 2.8854808039463498e-9,
      "minQuadratic": 0.00018523884400848694,
      "blockMAC": 144,
      "denseMAC": 432
    },
    {
      "n": 9,
      "steps": 2400,
      "maxLocal": 1.125190454663989e-7,
      "maxAccum": 5.328790595977741e-7,
      "maxAbs": 2.8409806417106775e-9,
      "minQuadratic": 0.00015126799334626664,
      "blockMAC": 198,
      "denseMAC": 1458
    },
    {
      "n": 12,
      "steps": 2400,
      "maxLocal": 1.0422926040295466e-7,
      "maxAccum": 3.7922175700638615e-7,
      "maxAbs": 2.9920891875256928e-9,
      "minQuadratic": 0.00022659501931062787,
      "blockMAC": 252,
      "denseMAC": 3456
    }
  ],
  "zeroRateQ": {
    "qtt": 5.000004166666667e-8,
    "qtb": -1.25e-11,
    "qbb": 5e-9
  }
}
```
相対誤差はFrobenius norm、最大絶対差は共分散要素。実姿勢誤差ではない。二次形式のランダム検査はPSDの完全証明でない。連続20stepであり長時間・強条件数・実際のclone切替/Joseph/重力更新は未検証。Node CLIそのものは未実行。

## 資源と採用条件
Wは最大3×12 float=144B、上三角theta blockとbias blockのstaging各6 float=計48Bを追加すれば旧Pを保存したまま有限性を確認してcommitする設計が可能（192B、A/B=72B、Q=144Bは別、ABI/stack未測定）。現JSは比較用に全出力行列を確保するため固定容量C++実装の実測ではない。主要MACはWの18nと上三角thetaの36、密行列2n^3との比較は6:144/432、9:198/1458、12:252/3456（最大92.71%削減、Q加算・遷移係数生成・検査・コピーを含まない）。仮に全処理10000cycle/IMU stepなら240MHz片コア41.67us、2コア合計200Hz 0.4167%、400Hz 0.8333%、1kHz 2.0833%。CPU実測値でない。高周期でのF/Q計算、名目姿勢積分、重力観測、排他/ログは別途評価。追加画像0B。既存方針・firmware/CIは変更しない。

## 次回
069 CI確認、固定容量C++のactive 6/9/12 block伝播、入力/出力不変の拒否契約、独立double参照とASan/UBSan。連続雑音Qの離散化と高角速度の検証、D/C immutable snapshot、nominal transaction、worker回収、実機評価を継続。
