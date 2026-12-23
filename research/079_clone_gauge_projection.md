# 079: clone限定の観測可能性制約と実C++任意軸回帰
2026-12-24 JST。開始main 5147e83beae44bf80e31611399739f372f309fd6。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、078、実C++伝播・Joseph・視覚commit・ヤコビアン・077試験・CIを確認。078 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51440478831 全22ジョブ成功。

## 問い
078の輸送gauge残差を、現行のJoseph更新の「先頭6列が零」という構造を維持しながら抑制できるか。OpenVINS https://docs.openvins.com/fej.html は同一線形化点を保つFEJ（一般VINSの4次元gauge）、Solà https://arxiv.org/abs/1711.02508 は右誤差とresetの参考。本案はそれらのコード移植やFEJそのものではなく、重力・地磁気なし回転のみ3次元gaugeでの観測可能性制約の独立比較。

H=[0,Hc], Hcはr×6、N_cは輸送Nのclone部分6×3。Hc'=Hc-(Hc N_c)(N_c^T N_c)^-1 N_c^T はfull rank N_cの場合にFrobenius最小変更で Hc' N_c=0。先頭6列を零のままにできる。全12列の射影とは異なり既存Josephの疎なHの契約を壊さない。残差zは最新予測のまま（本実験の仮定）。実装なら逆行列明示でなく3×3 Cholesky solve、有限・条件数/相対pivot・rank・摂動量チェック、異常時の棄却を要す。Nは実F、(I-KH)、Jr、clone複製・選択を通じて輸送し、単に新しい幾何基底で上書きしない。これは輸送基底に対する線形化制約で、真値精度や全体の確率整合性の証明ではない。

## 実行済み独立試験
tests/clone_gauge_projection.js は078を保った別ファイル。V8で実行、4×2011 step、200Hz、10Hz、各100画像・80採用/9skip/5invalid/6seed、通常10ms、期限切れ55ms。無雑音の合成真値回転、sigma=.02rad、二つの初期gauge分散差.2I、その他の設定は078同一。double dense演算。結果:
```json
{
  "checks": 8461,
  "baseline": {
    "a": {
      "peakProjected": 0.00009797616210295492,
      "peakChange": 0,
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
      "peakProjected": 0.00009797616210318298,
      "peakChange": 0,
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
    "transportedCovDelta": 0.0000018310513094340252,
    "freshCovDelta": 0.00011809265650121768,
    "nominalDifferenceDeg": 0.000009534728422814084,
    "biasDifference": 8.785719229978092e-12
  },
  "projected": {
    "a": {
      "peakProjected": 4.594365265244385e-16,
      "peakChange": 0.00006927963199830426,
      "seed": 6,
      "accept": 80,
      "skip": 9,
      "invalid": 5,
      "angleDeg": 0.4692703340614028,
      "biasError": 0.0010178483741963762,
      "peakFresh": 9.607590219126707e-15,
      "peakTransport": 0.0000979761621029189,
      "peakReset": 0.0030111664870540234,
      "peakCorr": 0.0029157099740955922,
      "minDiag": 0.0004894166369448723,
      "peakSym": 8.972055221086768e-17,
      "meanNis": 0.001057233231265364
    },
    "b": {
      "peakProjected": 3.680231288099056e-16,
      "peakChange": 0.00006927963199842283,
      "seed": 6,
      "accept": 80,
      "skip": 9,
      "invalid": 5,
      "angleDeg": 0.46927033406140395,
      "biasError": 0.001017848374196259,
      "peakFresh": 1.0742107008866509e-14,
      "peakTransport": 0.0000979761621031289,
      "peakReset": 0.0030111664870541514,
      "peakCorr": 0.002915709974095438,
      "minDiag": 0.0004894166369447867,
      "peakSym": 7.585789386830693e-16,
      "meanNis": 0.0010572332312653867
    },
    "transportedCovDelta": 1.260018527570296e-14,
    "freshCovDelta": 0.000001369045671378182,
    "nominalDifferenceDeg": 6.9546230049520495e-15,
    "biasDifference": 2.857190149740019e-16
  }
}
```
未白色化の最大||H N||_F は baseline 0.00009797616210295492、射影後 4.594365265244385e-16。最終P差の輸送gauge予測からのFrobenius誤差は 0.0000018310513094340252 → 1.260018527570296e-14。名目姿勢誤差は 0.46927038520473846 → 0.4692703340614028 degで、真値精度の改善はほぼない。fresh基底でのP差は非零のままであり、投影でreset微分の幾何的差が解消するとは主張しない。NISは無雑音記述量、NEES/NIS校正・PSD固有値・FP32条件は未検証。

## 実C++任意軸回帰（新規、実行未確認）
tests/clone_3d_gauge_host.cpp は077既存試験の時刻・SO(3)スナップショット・jitter付きCholesky検査を再利用。実propagateCloneAtomic/finishClonePairAtomic/実F/K/Jrの輸送を計測し、3D非零gauge漏れを検出することを期待。真値の指数写像は独立double quaternion。カメラ外部回転は077と同じx軸90度（JSのCとは異なる）。CIでC++およびJSを実行するよう追加。ローカルgitはDNSで接続不能、C++コンパイル・試験は未実行。新CI結果待ちであり、C++再現成功と記載しない。

## 資源（設計上の試算）
N=12×3 float 144B。clone部分はビューで再利用。Gram 3×3 36B、HcN_c 3×3 36B、射影差3×6 72B（in-placeなら削減可）、合計一時144B＋Cholesky小領域。rank3の密な積は Gram54、HcN_c54、3×3×3×6の最終積54、合計162 MAC/画像＋3×3分解/solve、検査・メモリ転送。200HzでFの先頭3×6とNの6×3を使えば54 MAC/step（10,800 MAC/s）、視覚30Hzで4,860 MAC/s（積のみ）、両者合計15,660 MAC/s、仮に10cycles/MACなら240MHz片コア0.06525%、2コア合計0.032625%。reset/補正・clone操作・検査は別。公称仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM 。実機CPU/RAM計測なし。追加画像バッファ0B、今回の製品追加CPU/RAMは0（テストのみ）。

## 次
新CIで3D実C++の結果を確認、必要ならテスト修正。次はノイズ付き観測とgyro/bias RWでobservable-space NEES/NIS、FP32射影のrank/条件検査、FEJ/世界座標誤差との比較。画像worker/所有権と実機診断は引き続き必要。既存方針・ファームウェア・基準試験は変更しない。
