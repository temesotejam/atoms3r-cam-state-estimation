# 078: 3D非零姿勢注入後のgauge輸送反例
2026-12-24 JST。開始main 0302c9306747de16fffc7f162ef58f82323e343d。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、077、clone_visual_jacobian.hpp、clone_visual_commit.hpp、clone_joseph_update.hppのreset箇所を確認。
077 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51428274180 全22ジョブ成功。hostログで6011 step×2、各seed18/accepted240/skip25/invalid17、yaw誤差0.00746298093rad（初期分散小）、bias誤差-0.000248026103rad/s、gauge共分散差最大1.08510256e-5を確認。これは既存C++平面統合試験のCI結果であり実機ではない。

## 問い・理論
任意軸回転で非零補正を繰り返すと、各観測のHがその時点のgaugeを消すだけで履歴全体の未観測性を保証できるか。重力・地磁気なしの姿勢のみモデル、右誤差、worldからの共通左回転の基底は各姿勢R_i^T（biasは零）。D=C R_obs^T R_ref C^T、H=[D C,-C]（参照・観測列）なので各時点でH N_fresh=0。ところが右注入R'=R Exp(d)のresetはG_i=J_r(d)であり、新しい幾何gaugeはExp(-d) R^T。一般にJ_r(d) R^T != Exp(-d) R^T。一次差は約0.5[d]x R^T。これは通常のreset微分が誤りという意味ではなく、有限補正・再線形化を跨ぐ線形化整合性の問題。N_transportをF、(I-KH)、G、clone生成/選択で輸送し、次のH N_transportを調べる。新しいNだけを毎回検査する平面テストでは見逃せる。OpenVINSのFEJ説明 https://docs.openvins.com/fej.html は重力あり一般VINS（4未観測自由度）の例、今回の3回転gaugeとは区別。Solà https://arxiv.org/abs/1711.02508 (v1, 2017) は右誤差とresetの原典。外部コード移植なし、上流SHA未固定。

## 実行した独立合成思考実験
tests/clone_3d_gauge_transport.js（Node互換JS、今回はV8で実行）。200Hz、2011step=10.055s、100画像/10Hz、通常10ms遅延、17枚毎55ms期限切れ、11枚毎欠測。非単位C=Exp([.41,-.28,.17])、時変非平面角速度、真bias=[.031,-.022,.017]rad/s、初期bias0、初期P=.02I、比較runは初期姿勢共分散に.2I追加。真値相対回転から左Log残差を生成（観測ノイズなし、仮定sigma=.02rad）、密double Joseph更新、厳密SO(3)右Jacobian、物理F、Qは4分割Simpson積分（白色gyro密度二乗1e-5、bias RW 1e-7）。実QR/画像・既存C++を使用しない独立基準。検査は有限/非負対角、日程、瞬間gauge、意図した反例の検出。PSD全固有値・NEES・確率校正は未検証。
実行結果（normはFrobenius、角度はdeg、biasはrad/s、Hは白色化前）:
```json
{
  "checks": 4228,
  "a": {
    "seed": 6,
    "accept": 80,
    "skip": 9,
    "invalid": 5,
    "angleDeg": 0.46927038520473846,
    "biasError": 0.0010178483968496972,
    "peakFresh": 2.062431672318825e-14,
    "peakTransport": 0.00009797616210295492,
    "peakReset": 0.003011166487054224,
    "peakCorr": 0.00291570997409564,
    "minDiag": 0.0004894189632811799,
    "peakSym": 7.101179759919455e-17,
    "meanNis": 0.001057233229341589
  },
  "b": {
    "seed": 6,
    "accept": 80,
    "skip": 9,
    "invalid": 5,
    "angleDeg": 0.46926964685908595,
    "biasError": 0.0010178483970010315,
    "peakFresh": 1.282181801045964e-14,
    "peakTransport": 0.00009797616210318298,
    "peakReset": 0.0030111664870570787,
    "peakCorr": 0.0029157099740962766,
    "minDiag": 0.0004894190041484688,
    "peakSym": 6.418856410127229e-16,
    "meanNis": 0.0010572332293345712
  },
  "gaugeCovDifferenceFrobenius": 0.00011809265650121768,
  "nominalDifferenceDeg": 0.000009534728422814084,
  "biasDifference": 8.785719229978092e-12
}
```
両runの初期姿勢は同一真値。角度誤差は合成の初期基準からのドリフトであって絶対方位の観測ではない。H N_transportの非零は線形化履歴のnullspaceが一致しない反例。共分散差は非線形な2run比較であり単独で過信の証明ではない。meanNisは理想無雑音の記述値であり統計検定でない。まず既存C++任意軸回帰でこの現象を測定し、FEJ/observability-constrained案またはworld座標誤差表現の比較を行う。resetの単純置換は正当化されないため本体には未採用。

## 計算資源
今回のgauge監査はhost専用。最大12x3 FP32 N=144B、3x3残差36B、密な12x12×12x3の輸送432 MAC/回（実際はブロックFでさらに削減可能）、H×Nは3x12×12x3=108 MAC/観測。全伝播で密輸送を仮定すると200Hzで86,400 MAC/s、10Hzの観測検査1080 MAC/s、reset・追加診断・転送は別。仮に1 MAC=10 cyclesなら前者は240MHz片コア0.36%（2コア合計0.18%）。命令・メモリ・OSを含む実測ではなく、製品への追加RAM/CPUは今回0。公式ハード https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core、最大30fps）。既存方針、ファームウェア、CI定義は変更しない。
次: 実C++の任意軸連続融合でgauge輸送と観測誤差を測る。gaugeを保つ候補は独立真値とノイズ付きNEES/NISで比較し、実画像worker/所有権と並行して進める。実機未接続。
