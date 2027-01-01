# 267 三値静止証拠による通常重力観測制御と時刻TTL
2027-01-01 / V8 FP64ホスト合成 / 採用保留

## 問い
#266（main 7f180e4b64b2f6e3408fdd0cc9cb7b438f0b80c4）では救済のみを独立証拠で制限したため、通常更新が汚染観測を採用する。通常更新も moving/unknown/stationary で制御する場合、遅延・欠測・持続偽静止に対する利益と損失は何か。基本4文書、研究索引、#266報告・コードを確認。既存フィルタの変更ではない。

## 方法
#266単軸角度KFに倣う新規seed。真値静止、初期誤差sd=.03/.06rad、200Hz/5秒、重力10Hz、R=.004²、P0=.03²、Q=1e-6 dt、NIS=3.841458821、ノルム±.03、角速度救済閾値.05rad/s、P床3deg²、最大救済1deg。clean、等ノルム5deg外乱を重力標本6–50または6–25（release）に加える。証拠は5Hz（奇数観測標本）、時刻遅延0/200/500ms、TTL300ms（端点含む）、到着後のみ使用。idealは観測時の真値でラベル、noisyは20%欠測と軌跡単位5%持続偽Sを合成（同一seed、乱数系列間独立性の厳密保証なし）。S連続3は別々の連番証拠（200ms間隔）のみ、欠番/M/期限切れで解除、再利用で増加しない。固定遅延で順序逆転なし。救済は3連続NIS棄却も必要。Mは並進外乱の代理ラベルであり一般の回転/等速移動を意味しない。
- hard: NISのみ、rescue-only: Sで救済のみ許可（通常更新は従来）。
- tri: Mなら通常/救済とも拒否、Uは通常NISのみ。
- tri-soft: triに加えUの採用後Rを16倍（NISは元のRで判定し、ゲートの拡大なし）。
- tri-strict: Uも拒否。tri-latch: triのTTLを無効化する対照。
- staleは通常採用から3重力更新以上経過。精度保証ではない。
比較腕・遅延・条件間で真値とIMU/重力乱数を共用。256 seed/条件で、腕合計を独立標本数と呼ばない。

## 実行結果
V8で同じ関数を2回実行しJSON完全一致。各回 55296 軌跡、55296000 伝播、2764800 重力更新、5579331 assertions PASS。Node CLI/CI未実行。全216条件の数値はコードがJSON出力。下表はsd=.06radの抜粋。peak95は外乱中最大誤差のnearest-rank 95分位、cleanは0。汚染/正常採用率は救済含む。回復はrelease後0.5deg以内に一度到達した軌跡（256中）、その他0。

|外乱|証拠|遅延ms|腕|最終RMSE deg|外乱peak95 deg|汚染採用%|正常採用%|汚染救済数|解除後回復数|
|---|---|---:|---|---:|---:|---:|---:|---:|---:|
|clean|ideal|0|hard|2.74793|0.00000|-|71.289|0|0|
|clean|ideal|0|rescue-only|0.07126|0.00000|-|92.586|0|0|
|clean|ideal|0|tri|0.07126|0.00000|-|92.586|0|0|
|clean|ideal|0|tri-soft|0.07126|0.00000|-|92.586|0|0|
|clean|ideal|0|tri-strict|0.07126|0.00000|-|92.586|0|0|
|clean|ideal|0|tri-latch|0.07126|0.00000|-|92.586|0|0|
|clean|noisy|200|hard|2.74793|0.00000|-|71.289|0|0|
|clean|noisy|200|rescue-only|0.07103|0.00000|-|89.781|0|0|
|clean|noisy|200|tri|0.07103|0.00000|-|89.781|0|0|
|clean|noisy|200|tri-soft|0.07249|0.00000|-|90.188|0|0|
|clean|noisy|200|tri-strict|0.07302|0.00000|-|69.219|0|0|
|clean|noisy|200|tri-latch|0.07103|0.00000|-|89.844|0|0|
|clean|noisy|500|hard|2.74793|0.00000|-|71.289|0|0|
|clean|noisy|500|rescue-only|2.74793|0.00000|-|71.289|0|0|
|clean|noisy|500|tri|2.74793|0.00000|-|71.289|0|0|
|clean|noisy|500|tri-soft|2.74820|0.00000|-|74.344|0|0|
|clean|noisy|500|tri-strict|3.30661|0.00000|-|0.000|0|0|
|clean|noisy|500|tri-latch|0.07171|0.00000|-|88.289|0|0|
|persistent|ideal|0|hard|2.69414|5.68114|11.936|68.984|0|0|
|persistent|ideal|0|rescue-only|2.26362|5.19860|13.385|74.375|40|0|
|persistent|ideal|0|tri|2.19859|5.14653|0.625|74.375|40|0|
|persistent|ideal|0|tri-soft|2.19859|5.14653|0.625|74.375|40|0|
|persistent|ideal|0|tri-strict|2.19859|5.14653|0.625|74.375|40|0|
|persistent|ideal|0|tri-latch|2.19859|5.14653|0.625|74.375|40|0|
|persistent|noisy|200|hard|2.69414|5.68114|11.936|68.984|0|0|
|persistent|noisy|200|rescue-only|3.92433|5.63600|47.031|68.984|151|0|
|persistent|noisy|200|tri|3.90379|5.63600|15.530|68.984|151|0|
|persistent|noisy|200|tri-soft|3.88586|5.63601|15.903|70.547|151|0|
|persistent|noisy|200|tri-strict|2.88811|5.87395|6.016|31.875|150|0|
|persistent|noisy|200|tri-latch|3.07253|5.63600|8.030|68.984|155|0|
|persistent|noisy|500|hard|2.69414|5.68114|11.936|68.984|0|0|
|persistent|noisy|500|rescue-only|2.69414|5.68114|11.936|68.984|0|0|
|persistent|noisy|500|tri|2.69414|5.68114|11.936|68.984|0|0|
|persistent|noisy|500|tri-soft|2.69530|5.72016|12.344|71.719|0|0|
|persistent|noisy|500|tri-strict|3.30661|6.91928|0.000|0.000|0|0|
|persistent|noisy|500|tri-latch|3.91350|5.72016|9.149|68.984|155|0|
|release|ideal|0|hard|2.62723|5.55776|11.973|70.156|0|193|
|release|ideal|0|rescue-only|0.07259|5.19860|13.828|88.906|40|256|
|release|ideal|0|tri|0.07291|5.12694|1.406|86.367|40|256|
|release|ideal|0|tri-soft|0.07291|5.12694|1.406|86.367|40|256|
|release|ideal|0|tri-strict|0.07291|5.12694|1.406|86.367|40|256|
|release|ideal|0|tri-latch|0.07291|5.12694|1.406|86.367|40|256|
|release|noisy|200|hard|2.62723|5.55776|11.973|70.156|0|193|
|release|noisy|200|rescue-only|0.68922|5.55776|44.922|72.422|150|251|
|release|noisy|200|tri|0.61320|5.55776|16.348|70.755|150|252|
|release|noisy|200|tri-soft|0.61378|5.57051|16.602|71.159|150|252|
|release|noisy|200|tri-strict|0.62124|5.84170|7.695|56.315|149|252|
|release|noisy|200|tri-latch|0.61771|5.55776|10.215|73.424|154|252|
|release|noisy|500|hard|2.62723|5.55776|11.973|70.156|0|193|
|release|noisy|500|rescue-only|2.62723|5.55776|11.973|70.156|0|193|
|release|noisy|500|tri|2.62723|5.55776|11.973|70.156|0|193|
|release|noisy|500|tri-soft|2.62913|5.69432|12.441|73.750|0|193|
|release|noisy|500|tri-strict|3.30661|6.91928|0.000|0.000|0|33|
|release|noisy|500|tri-latch|0.79135|5.69320|12.715|59.635|153|248|

### 解釈
ideal/0ms persistent の通常汚染採用は rescue-only 1542/11520、tri 72/11520。サンプリング間の外乱開始は即時には検知できない。500ms遅延ではTTL300msの全証拠が期限切れとなる。clean/noisyでtri-strictは正常採用0、RMSE 3.30661deg（hard 2.74793deg）。期限切れを拒否するだけでは観測可用性も失う。persistent/noisy/500msのtri-latchは古いSを外乱中2226更新使用、汚染採用1054、tri-strictは0だが正常採用もゼロ。誤判定が継続する場合はTTLだけでは解決しない。tri-softは元ゲートで採否を決めた後に利得を下げる経験的方式で統計的整合性未検証。外乱中だけ拒否するoracleを実機で再現できるとは限らない。

## 資源・設計
実装案: uint64_t source_us、uint8_t state/confirm/valid、必要ならuint32_t sequence、時刻差比較。自然整列で16–24B程度の追加状態（ABI未測定、キュー・証拠生成除外）。1重力更新に時刻差/比較/分岐等を20 primitive相当と仮定、10Hz×20×10cycles=2000cycles/s、2×240MHzに対し約0.000417%（部分理論値、FP演算/64bit命令/同期/画像処理別）。追加画像0B。本番負荷変更なし。証拠は画像露光時刻をIMU時刻に変換し、発行時刻でTTLを更新しない。重複・順序逆転・reset epoch・uint64境界は次回。Mは重力の汚染証拠と区別し、実回転だけでは重力更新禁止にしない。採用保留。

## 原典
- OpenVINS, Zero Velocity Update: https://docs.openvins.com/update-zerovelocity.html （慣性・視差判定と退化、現在の方式はZUPTではない）
- Suh et al., Attitude Estimation Adaptively Compensating External Acceleration, JSME 2006: https://doi.org/10.1299/jsmec.49.172 （外部加速度方向を使った観測共分散調整。今回の16倍は独自仮定）
原典コミット未固定。

## 次回
3D閉ループで回転と並進を区別する証拠契約、実特徴共有・撮影時刻/遅延・非同期out-of-order/epoch、1kHz/長時間、純FP32 C++、V1B磁気欠測監査、#242 atomic D/F・#243/#244 C++、bank owner/cycle/WCET/backlogと最低視覚頻度、#225/#223/#216/#217/#207統合、実機。CI・target・実機・真の静止検出・共分散整合性は未検証。基本方針変更なし。
