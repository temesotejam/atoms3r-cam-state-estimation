# 240: 同一入力でbinary-onlyとblock品質管理を分離評価
2026-12-31 JST / 開始main d100d05f3e9f137007919aca4a048864f593433d

## 問い
#239は線形走査との比較で、二分探索とblock要約の寄与を分離していなかった。#239、README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引末尾、clone_gyro_history.hpp、clone_thermal_gyro_history.hppを確認。同一trace/同一queryを全Kと対照に与え、binary-onlyに対して毎tickの要約維持が得かを検討する。基本方針・本番コードは未変更。

## 実験
tests/gyro_block_quality_ablation.js、V8で関数本体実行。seed240。200/1000Hz、N=25/125区間（N+1 raw標本）、K4/8/16、2 epoch・各3秒、dt±20%、通常/異常、100ms/10ms latest、任意区間・ゼロ長・coverage不正。時刻・温度観測はBigIntでuint64範囲を模擬し、一方のepochはUINT64_MAX-4000000から開始。3軸の補間と温度補正に各FP32丸めを使用。pushは単調時刻、有限値、温度観測単調、同じ観測時刻の補正不変、missing時補正ゼロを検査するモデル。極値rate、gap、strict温度、リング上書きを注入する。実C++クラスそのものの実行ではない。rebase、advance callback、epoch最大値、ID wrap、並行処理、全入力契約の網羅は未検証。
全25183 query（高位時刻12591）、block比較75549、不正push拒否2496（3候補合計）、status/count/quality一致。対照は線形走査（同じ区間数・品質・補間式）、binary-onlyは最初の右標本を探索後raw走査、blockは#239同様の時系列fallback。線形とbinaryの制御フローは共有しており独立oracleではない。

## 同一入力・通常条件の正常latest平均
|Hz|lag ms|K|件数|線形|binary-only|block|追加block端点header参照|
|---:|---:|---:|---:|---:|---:|---:|---:|
|200|100|4|388|24.97|25.44|13.07|4.12|
|200|100|8|388|24.97|25.44|14.51|1.56|
|200|100|16|388|24.97|25.44|21.15|0.29|
|200|10|4|400|24.54|7.46|7.46|0.00|
|200|10|8|400|24.54|7.46|7.46|0.00|
|200|10|16|400|24.54|7.46|7.46|0.00|
|1000|100|4|1934|124.90|107.41|35.09|24.11|
|1000|100|8|1934|124.90|107.41|26.51|11.56|
|1000|100|16|1934|124.90|107.41|28.22|5.28|
|1000|10|4|1994|122.81|17.44|12.56|1.63|
|1000|10|8|1994|122.81|17.44|15.30|0.30|
|1000|10|16|1994|122.81|17.44|17.44|0.00|

訪問単位=raw評価+線形skip+二分比較+block検査。追加block端点header参照は別列（上記block値に未加算）。その他header/loop/メモリアクセス・更新・回転演算は含まない。cycle値ではない。100ms/1kHz/K8でbinary-only→blockの差は80.90単位/query。10msでは2.13単位/query。短区間では追加headerと維持費を含めると要約の採算は悪化し得る。

## 資源と選択
二分探索単体は既存の単調リングに対して追加永続RAM 0B（理論）。品質block追加は#239と同じ16B/要約仮定でN125/K8の18要約=288B（ABI未測定）。画像追加0B。100cycle/訪問・視覚10Hz・IMU1kHzの仮定ならbinary-onlyに対する維持費上限は80.90 cycle/tick（header別、費用が同一と仮定）。実測でない。10ms/100msの混在割合や視覚補正の成功頻度に応じて損益分岐を再計算する。二分探索を低リスク候補として先に実C++へ適用し、品質要約は既存事前積分の維持と統合した場合だけ比較する。変更は研究用のみ。

## 一次資料・新しい確認
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d100d05f3e9f137007919aca4a048864f593433d/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d100d05f3e9f137007919aca4a048864f593433d/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/d100d05f3e9f137007919aca4a048864f593433d/tests/gyro_block_quality_model.js
- https://docs.m5stack.com/ja/core/AtomS3R-CAM および https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-31確認）。更新履歴に2026-12-29のC126-CAM-V1B発売とBMM150削除が明記されており、#238の記載差を公式に解消。旧SKUと新SKUを区別し、6軸+視覚を共通基準とする。絶対yawは地図/外部方位等なしに保証しない。実機SKUは未確認。PROJECT_POLICYのハードウェア想定は勝手に変更しない。
前回mainのpush CI検索0件。本試験はNode CLI/ESP32/CI/実機未検証。次は実C++のbinary-only候補を既存16標本契約と同一入力で比較し、長履歴でのtarget cycle/WCET、温度rebase・事前積分共有・共分散を検討する。
