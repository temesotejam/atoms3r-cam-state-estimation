# 157: 固定容量C++温度ZOH履歴と区間鮮度preflight

2026-12-27 JST。開始main f052fdab6dd61a7970cd967763dd24c3ceaa6295。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、156/104、実include/clone_gyro_history.hppとclone_live_output.hpp確認。従来実装・本番・CI・基本方針を変更せず、独立したC++11候補を追加。

## 問い
温度読出し欠測とgyro欠落を区別し、遅延画像replayが温度期限境界を跨ぐ際に不適切な品質宣言や部分更新を避けられるか。156のZOH契約を既存16点ring/二巡preflightの構造を使った独立候補として実装する。既存クラスそのものは変更しない。

## 設計
- 各標本にraw 3軸rad/s、温度補正3軸rad/s、gyro時刻・温度観測時刻（各64bit us）、断絶フラグを保持。左端補正を区間全体に固定し、rawのみ線形補間する。残差biasはcallback側で一度だけ引く。温度は受理後のgyro境界から有効とし、遡及なし。
- 温度未取得はobserved=0、補正0に限定。取得後の欠測では最後の補正と観測時刻を保持（観測時刻の逆行/同一時刻の補正変更は禁止）。未来温度、非有限値、異epoch、不正時刻を拒否。観測timestampは読出し成功時刻を単調時計で記録する想定。実読出し/センサ内更新遅延は未検証。
- 区間終端hiと左温度観測時刻の差がmaxAge以下ならfresh、超過ならstale。期限ぴったりで終了する部分区間はfresh。温度更新直前までの古い区間が新しい温度で正常化されることはない。初回未取得missing、ゼロ長none。要求範囲の最悪品質を返す（callback失敗時も全要求範囲の品質であって成功prefixの品質ではない）。
- 厳格モードはstale/missingが一部でも含まれる場合、実callbackを一度も実行しない。許容モードは保持値（未取得なら0）で積分を継続するが品質低下を返す。許容は精度保証ではない。gyro欠落/数値異常はどちらも拒否。callback失敗時のprefixのみ確定という104契約は維持。
- maxAgeは呼出し元で設定。試験の5msは境界検査用であって実機の推奨値ではない。履歴のみでは同一モデルかを完全に証明できない（新しい観測時刻と同時に係数変更すれば検出不能）。校正変更にはownerのquiesce、総bias rebase、epoch切替と旧ticket破棄が必要。未実装。
- 本候補にlatestTime/既存live output/IMU ingress/atomic propagationとの接続は未追加。新しいstatus/qualityをAPIへ伝播する必要があり、drop-in replacementではない。実機採用未確定。

## ホスト試験（合成入力・実C++）
Debian x86-64 g++ 14.2.0、C++11。通常-O2 -Wall -Wextra -Werror -ffp-contract=offと、-O1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pieで実行。両方PASS。
再現:
`g++ -std=c++11 -O2 -Wall -Wextra -Werror -ffp-contract=off -Iinclude tests/clone_thermal_gyro_history_host.cpp -o /tmp/thermal157 && /tmp/thermal157`

seed 0x157cafe。5000ケース、1〜5ms周期、24点投入して8点上書き、2^55 us起点、部分始終端、温度補正段差最大1rad/s（計算ストレスであり実温度係数ではない）。線形rawの成分積分と温度段差のdouble解析式に対する最大差4.71046921e-09 rad。SO(3)実姿勢誤差ではない。温度期限を1us刻みで10000点×2モード＝20000件、期限超過の厳格拒否/許容継続を確認。15 callback失敗位置、初回温度欠測、温度逆行、未来値、非有限、gyro断絶、ゼロ長も検査。最初の試験は定数成分のfloat完全一致assertが失敗したため許容差1e-6に変更し再実行。通常/ASan+UBSan成功。実baselineとの差分実行は未実施（原文構造を参照）。ローカルcurlはDNS失敗したため独立候補をローカル作成しGitHub連携へ転記、blob一致で検証する。
試験済みblob: header 5a469cec26d0f5d19fc6e0f15634bbe6311f5519、test 40eccde9be809f60fd1932a043910482175aea6b。

## 資源・tradeoff
ホストsizeof 784B (48B×16＋管理16B)、104の400Bに対して+384B。156の128〜256B案より増加した理由は正確な鮮度判定用64bit時刻とalignment。同時に両履歴を保持する場合は+784B。置換時だけ+384B。追加画像0B、動的確保なし、16標本で保持時間75ms (200Hz)、15ms (1kHz)。最大15区間×2巡=30評価。各区間で3減算、時刻差と品質比較、追加push検査。仮に追加60 cycles/評価、200Hz全区間replayなら360000 cycles/s、240MHz×2で全体0.075%（片core0.15%）。実機CPU/ABI/OS/共分散/通信・pushの負荷を含まない。温度時刻を別ringに圧縮する案は次回以降に比較。

## 原典
- https://www.bosch-sensortec.com/en/products/motion-sensors/imus/bmi270 （gyro TCO ±0.02 deg/s/K、公開仕様。2026-12-27再確認）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （公称240MHz dual core）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/f052fdab6dd61a7970cd967763dd24c3ceaa6295/include/clone_gyro_history.hpp （既存履歴）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/f052fdab6dd61a7970cd967763dd24c3ceaa6295/include/clone_live_output.hpp （既存公開replay）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/f052fdab6dd61a7970cd967763dd24c3ceaa6295/research/156_gyro_thermal_history_replay.md （独自ZOH契約）

## 次
既存live output/atomic/ingressとの同一C++比較、latestTimeと品質伝播、校正epoch/総bias rebaseと旧ticket拒否、温度と視覚の同時欠測復旧、CI登録とESP32ビルド、実機ログ。実機・実画像・実温度取得・CPU実測なし。
