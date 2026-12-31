# 251: 3D入れ子相対誤差の連続有限注入・絶対補正量ゲート
2026-12-31 JST / 開始main a0354a08bf0b5bbbe3e33db51768622c916c53ca
README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、#247/#248/#250、#250試験、現行include/clone_joseph_update.hpp (blob 3ce19512317ee7b150ca07fc89416361656a25ee) を確認。#250 head push workflow検索0件、CI未確認。

## 問いと方法
#250の零注入制限を外し、遅延観測を連続して採用・棄却する場合に、#247/#248の有限resetと昇格を接続できるか。右誤差の [l,b,c,d] から絶対注入 a_o=dhat+C a_c, a_i=lhat+N a_o を復元、3姿勢のnormを判定する。採用時 C_new=Exp(-a_o) C Exp(a_c), N_new=Exp(-a_i) N Exp(a_o)。Jrによるresetの交差項 L=Jr(a_i)N-N_new Jr(a_o), D=Jr(a_o)C-C_new Jr(a_c) を #247 の8項差分級数で計算。resetのl行は [Jr(a_i),0,L C,L]、d行は [0,0,D,Jr(a_o)]。受理後 [l,b,d+C_new c] へ昇格。棄却時は元のC,N,Pを維持して旧参照へ戻す。
比較は入れ子FP64、入れ子FP32模擬、絶対座標FP64（Hに-C、絶対注入と各姿勢Jrで別経路、昇格後に相対座標へ戻す）。各方式が自らのKとdxから名目相対回転を更新。対照として採用時の交差reset省略と名目C,N更新省略を同時に行う誤実装も単回比較。名目回転とExp/Jrの係数生成はdouble、FP32積/累積はMath.fround・非FMA。合成イノベーションは全方式に共通、実際の観測残差を真値から再計算していない。推定biasの名目gyroへのフィードバックは含めない。Qは#250の簡略モデル。完全な閉ループ姿勢精度、非線形gauge/NEESの検証ではない。

## 実行結果
tests/gyro_nested_sequence_3d_finite.js (V8実行、Node互換、外部依存なし、blob 321f0a6dfc13bec75a93e12463423b0315097a0e)。
200/1000Hz、10Hz視覚、遅延0/1/10標本、gyro雑音密度1e-5/.005、静止/時変3D、各12観測、rank1–3白色化H。NIS閾値9、補正上限は分岐を確実に試す目的の0.0015rad (約0.086度)。最初の0.05rad上限の試作では角度棄却が0件でassert失敗したため、最終試験では閾値を小さくした。実運用推奨値ではない。
```json
{"sequences":24,"frames":288,"steps":17280,"accept":96,"nis":48,"limit":96,"invalid":48,"zeroLag":32,"zeroLagLost":0,"maxRelativeLocalFP32":0.00003639682794866853,"maxAbsoluteReferenceDifference":2.1424320086691147e-14,"maxNominalDifference":1.04735271301166e-14,"maxWrongLocalRelative":0.00004481586170449863,"decisionMismatch":0,"maxAcceptedAngle":0.0014488596515158491,"maxNisRelative":0.000014087628232184457}
```
全assert PASS。局所6x6共分散のFP32相対Frobenius誤差最大3.640e-5、絶対FP64経路との全9x9絶対Frobenius差最大2.142e-14（混合単位の数値比較）。名目相対回転のdouble経路間Frobenius差最大1.047e-14。NIS最大相対差1.409e-5。ゼロ遅延の角度分散および角度-bias相関を32/32維持。棄却時の候補P,C,N不変を検査。誤実装の局所相対差最大4.482e-5 (0.004482%)、小角条件でも影響が生じるが実機誤差率ではない。各方式の採否は一致。有限注入の最大採用角は0.001449radであり、大角度の連続採用は今回未検証。

## 資源（理論）
密12状態P576B、昇格後9状態324B、追加画像0B。8項差分級数の現行JS実装は1対につき3x3積23回（Y累積7、差分更新14、末尾2）、2対+L C で47回=1269 MAC/採用観測（係数生成、加算、共分散輸送、メモリ別）。30Hz全採用時38070 MAC/s、仮に10cycle/MAC、240MHz両コア合計に対し0.0793%（この項のみ、実測なし）。絶対補正復元は2 matrix-vector積18 MAC+6加算/ゲート候補、既存名目回転を共用できれば追加永続RAM 0B、C,N専用なら72B。級数scratchを順次再利用する設計例288B、実sizeof未計測。密参照コードの実行時間をESP32のCPU時間に換算しない。

## 原典
- https://arxiv.org/abs/1711.02508 (Solà, 2017、右誤差・reset)
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a0354a08bf0b5bbbe3e33db51768622c916c53ca/include/clone_joseph_update.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a0354a08bf0b5bbbe3e33db51768622c916c53ca/research/250_gyro_nested_sequence_3d_zero_innovation.md
外部コード移植なし。

## 次
現実的な補正上限と非零biasフィードバック・真値から再計算した残差・重力観測でgauge/NEESを評価。#242 atomic D/F・#243/#244 C++、bank owner、cycle/WCET、backlog/最低視覚頻度、#225/#223/#216/#217/#207統合。Node CLI、新CI、実C++、target/実機未検証。本番・基本方針・CI変更なし。
