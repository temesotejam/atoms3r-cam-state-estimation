# 249: 入れ子相対誤差の連続遅延観測・棄却・絶対注入上限（単軸）
2026-12-31 JST / 開始main 4a0f6100233673376ba8a1763e589afd2b81174f
README、AGENTS、PROJECT_POLICY、TINY_NN、索引、#248文書とコード、現行clone_joseph_update.hpp (blob 3ce19512317ee7b150ca07fc89416361656a25ee) を確認。#248のjosephのnis式はゼロベクトルを使うプレースホルダであり採用不可（#248はNIS未検証と明記）。現行C++はNISと各絶対姿勢注入角の上限を検査する。今回はその契約を線形単軸モデルで検証。

## モデル
通常状態 [r,b,c]（現在と参照の差、gyro bias、参照絶対誤差）。画像時刻に [l,b,c,d]=[0,b,c,r] を作り、遅延中 l'=l-dt*b+w。通常時 r'=r-dt*b+w。bias過程雑音なし。観測は d、S=Pdd+R、NIS=z²/S。比較座標は絶対 [i,b,c,o]、H=[0,0,-1,1]。Joseph更新、単軸reset Jacobianは恒等。採用時 [l,b,c+d]、棄却時は更新をせず [l+d,b,c] に戻す（旧参照維持）。後者はclone解消であり採否判定時のprior不変性と区別。実bank契約未統合。補正上限は相対成分でなく c、c+d、c+d+l の各注入量で検査。NIS閾値9、角度上限0.015/0.2radは合成用仮定。

## 検証
tests/gyro_nested_sequence_scalar.js (V8で実行、外部依存なし)。200/1000Hz、10Hz観測、0/1/4/10標本遅延、3雑音スケール、2初期相対bias相関、2注入上限、各80観測。決定論的な正規化innovation、外れ値とNaN注入。FP32模擬（Math.fround、積和分離）入れ子とFP64絶対座標参照を比較。共通絶対角分散0.09→0.9rad²でも相対分散が変化しないか確認。真値軌道/NEES/確率的NIS校正ではない。係数dt等はdouble生成。
```json
{
  "sequences": 96,
  "frames": 7680,
  "steps": 460800,
  "accept": 6077,
  "nisReject": 672,
  "limitReject": 259,
  "invalidReject": 672,
  "zeroLag": 1520,
  "zeroLagLost": 0,
  "maxRelativeVarianceError": 0.0000037272550760013315,
  "maxNisRelativeError": 0.000003269054322702438,
  "gaugeMaxError": 0,
  "wrongRelativeCap": 1
}
```
全assert PASS。棄却時の候補prior不変、ゼロ遅延採用時の相対分散ゼロ保持。相対注入上限だけでは c,d が各約0.15radでも o が約0.30radとなり棄却を見逃す反例を確認。gauge分散変更は相対誤差/biasとgaugeの初期相関なし、単軸限定。3D輸送gauge保持を保証しない。FP64絶対参照の弱分散差分にも有限精度誤差がある。

## 資源試算
3D 12状態密P576B、9状態324B、追加画像0B。NIS計算は既存と同等、絶対注入再構成は3x3行列ベクトル積2回（18 MAC）＋6加算、角度二乗ゲートは既存と同数。30Hzで540 MAC/s、1 MAC=10cycle仮定・240MHz両コア合計で約0.001125%（加算/分岐/メモリアクセス除外）。一時補正ベクトル2本なら24B、既存scratch再利用可能性あり。棄却時の旧参照復帰Tは相関を含み単純な分散加算では不可。3DではNの回転が必要。実CPU時間未測定。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà、誤差状態注入/reset)
- https://docs.openvins.com/ (MSCKF、cloneベース融合の背景)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz×2、V1B BMM150削除は#240で既確認)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4a0f6100233673376ba8a1763e589afd2b81174f/include/clone_joseph_update.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/4a0f6100233673376ba8a1763e589afd2b81174f/research/248_gyro_nested_promotion.md
外部コード移植なし。

## 次
3D連続物理F/Q、NIS/絶対注入上限、非零resetとgauge輸送、拒否時の旧参照復帰対新bank昇格契約、実C++。#242 atomic D/F、#243/#244 C++、cycle/WCET、owner/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合。Node CLI/CI/実機未検証。基本方針・本番・CIは変更なし。
