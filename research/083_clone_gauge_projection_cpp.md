# 083: 固定容量C++ FP32 clone gauge射影
2026-12-24 JST。開始main b037a04564ee5e81be280a2033abcbeeb786365a。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、080・082、既存clone_visual_jacobian/commitと3D回帰を確認。082時点CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51480824982 は22/22ジョブ成功。

## 問い
080のFP32模擬MGS2を固定容量C++11で実行し、既存の3×6 clone-only Hに適合させられるか。観測可能性の原典背景: https://docs.openvins.com/fej.html 。今回の射影はFEJそのものではない。ハードウェア公称仕様: https://docs.m5stack.com/en/core/AtomS3R-CAM 。
Nは履歴から輸送された6×3 gauge、Hはreference/observationの順。rank=1..3は活性測定行数。Nを最大絶対成分で規格化、二回再直交化MGS、残存normがそれまでの最大の1e-4以下なら棄却、Qの直交誤差2e-5以下を確認。Hの各活性行からQ方向を除く。有限値、H絶対値1e9以下の暫定検査。変更は候補バッファで完結し、失敗時はHの全バイトが不変。inactive行も維持。閾値は未採用の暫定値で厳密な条件数保証ではない。残差・雑音・ゲート・輸送・reset・clone寿命は変更しない。本体は未接続。

## 実行済みホスト試験
g++ C++11 -O2 -Wall -Wextra -Werror -ffp-contract=off と -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer で同じ回帰を実行し双方PASS。seed 0x83a912cd、独立double単位クォータニオン由来の二つの直交行列を縦積みし1/sqrt(2)で規格化、Nの尺度1e-12/1/1e12、活性行1/2/3。丸め前の既知直交基底によるdouble射影を参照。合成Hであり実輸送基底ではない。
- 正常1800条件を受理、再射影1800回も成功。
- 重複列または1e-6摂動による近従属1800条件、NaN/Inf/零N/NaN H/無効rank 6条件を棄却、H不変。
- 最大相対射影誤差 2.37934433e-7、最大漏れ 2.36808183e-7、再射影差 2.41453203e-7（いずれも活性H元ノルムで規格化）。姿勢角精度ではない。
- テスト対象blob: header 36aae0e37795ac6ae7d8393f7498022a311caf1f、test 19a778006690404a648c1c1ed4a0292298ab32c4。

## 資源試算
Qと候補H 各72B、合計144B局所配列、少数スカラー。入力N72B、既存H72Bは別。heap/画像バッファ追加なし。rank=3で080の198主要MACに直交性チェック36 MACを加えて234 MAC/画像、3平方根・36除算。30Hz、10cycles/MAC仮定、480MHz相当の2コア合計に対する部分負荷0.014625%。平方根、除算、分岐、転送、輸送、実スタックは含まない。実機未測定。製品コード未接続なので実機の追加負荷はまだ発生しない。

## 次
既存3D回帰で実輸送NをFP32保持し、clone昇格/破棄とresetを同じトランザクションに組み込む前にtest-only比較を実施。実輸送基底・近閾値・変更量のゲート、NEES/NIS、画像worker接続と残差相関の実測が未検証。今回のヘルパーは単独CIを追加し基準方式は残す。基本方針およびsrcは変更しない。
