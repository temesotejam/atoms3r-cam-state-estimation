# 006: arduino-nano-lm 原典監査とキャッシュ再利用条件
2026-12-21 JST / Phase 0 / 基準main 15d28bac18d214fc77c9b9855b0bef0963f4018c。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、005を再確認。実機未接続。基本方針変更なし。

## 問い
AVR上の小型Transformerから何を転用すれば、AtomS3R-CAMで他処理の余力を残せるか。特にKVキャッシュが本当に時系列で再利用可能か確認する。

## 原典
MITの公開リポジトリ、固定コミット c08b28528b37c316a566557b174710c54d5bdd6f（2026-12-18 UTC）。以下を取得して監査した。
- [model.h](https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/firmware/nano-lm/model.h)、[dot.S](https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/firmware/nano-lm/dot.S)、[nano-lm.ino](https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/firmware/nano-lm/nano-lm.ino)
- [weights.h](https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/firmware/nano-lm/weights.h)、[export.py](https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/tools/export.py)、[train.py](https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/tools/train.py)
- [results.md](https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/docs/results.md)、[export_places_c8_a_tied.json](https://github.com/nejdetkadir/arduino-nano-lm/blob/c08b28528b37c316a566557b174710c54d5bdd6f/results/export_places_c8_a_tied.json)
- 作者の公開報告: https://www.reddit.com/r/arduino/comments/1yo7bab/i_got_a_136kparameter_transformer_running_on_an/ ; 二次記事 https://fabscene.com/new/make/arduino-nano-lm-transformer-2kb-ram-turkish-place-names/ （2026-12-20）。数値は原典を優先。

## パラメータ・RAMの確定（ソースからの計算）
d=32, H=4, head=8, F=128, N=8, V=30, 1層。線形層はbiasなし、RMSNormのgainのみ、入力埋め込みと出力行列を共有。
| 部分 | INT8パラメータ |
|---|---:|
| token embedding | 960 |
| position embedding | 256 |
| Q/K/V/O | 4096 |
| MLP 2行列 | 8192 |
| RMSNorm 3組 | 96 |
| 合計 | 13600 |
weights.h実配列を解析し個数と範囲をassertした。重みはAVR PROGMEMに置く。EXP_LUTは別途512B、文字表90B。活性値Q8.8 int16、K/V int8（KS=VS=3）。重みはテンソルごとの2の累乗スケール。ReLU、RMSNorm、整数sqrt、指数LUTを使用。モデル主要静的RAM: x/xn/q 各64B、hbuf 256B、K/V 512B、rng 4Bで964B。hbufをK/V一時領域・MLP・logitsで共用。headごとのscore32Bとexp16B等はスタック。全ファームウェアの静的RAM・スタックとは区別する。
作者報告はATmega328PB互換機で52.2ms/文字、最小空きRAM644B、Flash約20.7KB。400地名の3663窓で整数参照と出力確率一致、500生成サンプルでも一致。地名validation CEはfloat 1.907、整数1.914 nats/char。同容量にcount-pruneしたn-gram 2.240、制限なし6-gram 1.821（より良い）。これは地名の検証であり姿勢推定精度の根拠ではない。こちらで実機・全モデル推論を再現してはいない。

## 実際の演算経路（理論）
dist() は毎回全8位置にstep()を実行し、最後の位置だけQ/O/MLP/出力。K/Vは毎回再計算。1層で過去位置の入力埋め込み由来のK/Vだけが必要だから成立。2層以上の一般モデルや全点の出力では同じ省略はできない。
| 部分 | MAC/出力 |
|---|---:|
| K/V全8位置 | 16384 |
| Q/O 最終位置 | 2048 |
| MLP 最終位置 | 8192 |
| Attention score/value | 512 |
| 出力行列 | 960 |
| 計 | 28096 |
RMSNorm、埋め込み、softmax、シフト、メモリ、samplingを除く。行列MAC27584。dot.Sのコメントは約20 cycles/MAC（AVR）。これだけでも16MHzで約34.48ms（27584*20/16e6）。52.2msは作者の全体報告値でありESP32への単純換算はしない。INT16活性値×INT8重みなのでESP32-S3のINT8×INT8 SIMDにそのまま置換できない。活性値再量子化またはs16経路等を精度と比較する。

## ホスト思考実験: 絶対位置埋め込みがキャッシュを無効化する
固定weights.hから整数K/Vのみを独立JS計算。全30 token×8位置を評価し、同じtokenの位置p→p-1で比較。位置pの古いKVをそのまま使えるかをチェックした。
結果: 210/210の位置移動ペアで少なくとも1成分が不一致、全13440成分中13177不一致。対象は実際の配布済み重み。地名の有効な文脈に限定しない全組み合わせ検査。これはK/Vの差の検出であり、最終logitsや生成結果の差、実機のbit-exactnessは検証していない。JSの整数相当演算、対象入力でint32範囲チェック付き。Node CLI未実行、ホストJSエンジンで同じ関数を実行。
再現: [tests/nano_lm_cache_audit.js](../tests/nano_lm_cache_audit.js) に固定コミットweights.hをローカル入力する。外部重みは再配布しない。
離散30語彙だけなら全token×pos×K/Vを事前計算し15,360BのINT8表にする選択も理論上可能（RAM/Flashアクセス・実測未比較）。連続センサ入力にはそのまま適用できない。

## ロボット向け設計案（未学習・未測定）
連続特徴12次元→d32、N=8、1層、MLP64、出力8、最後の時刻だけ出力。入力線形を含みbias/Norm/Softmax除外。
| 構成 | MAC/出力 | 100Hz・8cycles/MAC仮定の全2コアCPU負荷 |
|---|---:|---:|
| 毎回8位置を再計算 | 26368 | 4.395% |
| 位置不変なK/Vをリング再利用 | 9344 | 1.557% |
| 単純MLP（8×12→32→8） | 3328 | 0.555% |
K/V再利用で64.56%削減。ただしトークン特徴は過去時点で固定し、窓内順位に応じた入力再正規化や可変絶対位置埋め込みを避ける。相対時刻をscoreへ加える等の方式は再学習・時刻欠落・バッファ初期化検証が必要。絶対位置を単に削ると精度が維持される保証なし。KV int8 512B（int16なら1024B）。単一コア処理で100Hz・全体5%のNN予算なら1ms/出力、240k cycles/出力、再計算型では平均9.1cycles/MAC以下、リング型25.7以下（その他処理込みでは余裕を残す）。上表は仮定の算数で実測ではない。
MLPを先に比較し、時系列NNは観測品質やバイアス残差に限って検討。入力・出力の単位、時刻、飽和、欠測、分布外検出を定義する。物理的な姿勢積分や座標変換をNNに置換しない。固定窓の数値型・丸め・飽和については移植時にC++と整数参照の一致を検証する。原典のAVR幅依存の式はそのまま移植せず、特にsigned左シフト、乗算・減算の型昇格、飽和を明示する。

## 次回
低負荷な従来手法を優先して計測用ファームウェアとIMU姿勢推定基準の設計・実装に進む。並行してカメラ取得・IMU予測探索の定量評価、次いで観測品質NNのMLP/Attention比較。実機ビルド、CPU/RAM実測、姿勢精度、全モデル再現は未完了。
