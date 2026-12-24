# 081: 遅延3D回転融合のobservable NEES/NIS合成評価
2026-12-24 JST。開始main 5d8b16d94d425a67c7d57df9e8b70a255716a3d8。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、079・080記録、079 JSを確認。直近Actions run https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51461703325 はsuccess（head 17d7dd38ae516d29c82bfae11a514adab8716c82、開始mainそのもののrunは取得できず）。

## 問い
輸送gaugeの射影で残差が消えることは、実際の推定誤差と共分散が一致することを意味するか。観測可能な相対回転と物理gyro biasを対象に、独立反復の平均NEES/NISを測る。参考: https://docs.openvins.com/eval-metrics.html 、Li/Mourikis https://doi.org/10.1177/0278364913481251 、観測可能性制約の原典 https://www.roboticsproceedings.org/rss05/p9.html 。本試験はこれらのコード移植・FEJ実装ではない。

## 手法
tests/clone_observable_nees.js の計算本体をV8で実行。固定seed 64本×2方式、各402 step、200Hz IMU、10Hz画像、10ms遅延、最初の1枚はseed、19回更新。両方式で同じ乱数列を使用。079のhelper、独立double密行列、右誤差、clone複製・選択、Joseph/reset、輸送N、clone列のみのdouble MGS2射影を比較。実C++ではない。
既知gyro入力を条件とする合成真値モデル。初期姿勢右誤差std sqrt(.02)rad、bias std .04rad/s、qg=1e-5 rad²/s、qb=1e-7 (rad/s)²/s、画像左回転雑音std .02rad。真値はBrownian bias増分と独立bridge積分・gyro角度白色雑音を注入。Qは零回転の閉形式（回転中の交差block補正省略、真値積分も近似）。画像は理想相対SO(3)観測で重力・磁気・並進・欠測・外れ値なし。独立画像雑音は隣接フレームの共有特徴による実際の相関を再現しない。
最後の画像補正前のNIS=z^T S^-1 z (3自由度)、observable NEES=e^T(J P J^T)^-1 e (6自由度)。eは真値/推定の相対clone回転左誤差とbias誤差。Jは**射影前**の物理相対回転ヤコビアンとbias選択。絶対姿勢3自由度をNEESに混ぜない。毎stepの相関サンプルを独立扱いせず、各試行1時点のみ。95%名目範囲は独立Gaussian・正しい線形共分散仮定でchi²(64*d)/64、SciPyのppfで算出。検定は探索的であり合格条件ではない。

## 実行結果
```json
{
  "checks": 61504,
  "trialsPerMode": 64,
  "stepsPerTrial": 402,
  "updatesPerTrial": 19,
  "baseline": {
    "meanNIS": 2.8189844550352166,
    "meanNEES": 6.665154034706343,
    "relativeAngleRMSEDeg": 0.3436184055121094,
    "biasRMSE": 0.05870045071758603,
    "maxRawLeak": 0.00021433283575106622,
    "maxUsedLeak": 0.00021433283575106622,
    "minMgsRatio": 0.9999148973536186,
    "maxProjectionChange": 0
  },
  "projected": {
    "meanNIS": 2.8189831983366043,
    "meanNEES": 6.6652294242012236,
    "relativeAngleRMSEDeg": 0.34362179264805,
    "biasRMSE": 0.058701162445629354,
    "maxRawLeak": 0.00021433283575104952,
    "maxUsedLeak": 6.856701638172899e-16,
    "minMgsRatio": 0.9999416039304653,
    "maxProjectionChange": 0.00015155646022303726
  },
  "nominal95": {
    "NIS": [
      2.4300096317185766,
      3.62914292573611
    ],
    "NEES": [
      5.181285539938678,
      6.877889309617919
    ]
  }
}
```
射影後のH N残差と、短い合成区間での相対回転・bias精度、NEES/NISを区別する。名目範囲内に入っても統計整合性の証明ではない。複数時点、長時間、試行数増加、実画像相関、観測棄却による選択バイアスは未評価。MGS比は実輸送のdouble残存列ノルム比（順序依存）であり、FP32や厳密条件数ではない。

## 資源
統計評価はホスト限定。製品CPU/RAM増分0、画像バッファ増分0。実機への常時計測NEESは真値なしでは不可。NISは既存innovation計算から取得する設計候補。080のMGS2主要198 MAC/画像、30Hzで5940 MAC/s、10 cycles/MAC仮定で2コア合計0.012375%（240MHz×2、平方根・除算・検査・転送を除く）を維持、実測ではない。公称仕様 https://docs.m5stack.com/ja/core/AtomS3R-CAM 。
次: 複数時点の独立反復・長時間/大補正・雑音不一致を追加し、実C++ FP32輸送とMGS2固定容量を評価。画像worker/実機診断は今後の課題。既存方針・ファームウェア・基準テストは変更しない。
