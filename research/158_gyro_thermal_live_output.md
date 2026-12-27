# 158: 温度履歴の公開replayとanchor品質継承

2026-12-27 JST。開始main a9afb8e4a20c5a97ae6b412ce90ff568315529cd。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、156/157、実clone_live_output.hpp/clone_gyro_history.hpp/clone_atomic_propagation.hpp/clone_lifecycle.hpp確認。基本方針、本番、従来baseline、CIは変更なし。

## 問い・設計
157の区間品質だけを公開姿勢に載せると、温度欠測を含むanchorから新鮮な区間のみreplayした際に誤ってfreshと表示できる。新しい温度観測は以前の積分誤差を消さない。
- thermal historyに2点最低条件のlatestTime追加。失敗時stamp不変。anchor先行wait、gyro期限超過stale_sample、未来標本invalid_time。時刻外挿なし。
- anchorQualityは妥当性検証済み再anchor以降の最悪品質。noneは温度依存積分なし、来歴不明はmissing。出力品質=max(anchorQuality, replayQuality)。ゼロ長も過去品質を改善しない。freshは温度来歴であって誤差保証ではない。
- strictはanchorまたは履歴のstale/missingを拒否、nominal step呼出し0。permissiveは保持温度/未取得なら0を使用し品質低下を返す。gyro gapは両方拒否。
- StepはcloneNominalCandidateと同signature、外部状態変更禁止。途中失敗でも局所q破棄、invalid出力のq/時刻はゼロ。温度補正はhistory、残差biasはadapterで一度だけ引く。
- ownerはepoch/時刻/revision/品質の整合snapshotを渡す。校正変更時の総bias rebase、旧ticket drain、再anchor、mailbox/atomic/ingressは未接続。画像1回受理だけで品質回復させない。

## ホスト試験
Debian x86_64 g++ 14.2.0、実thermal history/tilt.hpp（開始blob一致）＋独立double指数回転step（既存nominal kernel未実行）。
通常: g++ -std=c++11 -O2 -Wall -Wextra -Werror -ffp-contract=off -Iinclude tests/clone_thermal_live_output_host.cpp -o /tmp/thermal158 && /tmp/thermal158
ASan+UBSan: g++ -std=c++11 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/clone_thermal_live_output_host.cpp -o /tmp/thermal158san && /tmp/thermal158san
両PASS。200Hz・16点・2^55 us起点・温度段差位置14×anchor位置16×品質4×モード2=1792条件。温度期限20msは境界試験用、温度補正段差0.25rad/sは計算ストレス。単軸解析離散角との差最大3.29429053e-09rad（実機姿勢誤差ではない）。欠測後fresh、ゼロ長、gyro期限、anchor先行、異epoch、途中step失敗、gapも検査。品質matrixはworst helperを共用、明示的境界assertを別に設けた。長時間の温度/視覚同時欠測は未検証。
試験済みblob: history a19a4d14adee62d5a2725f7e571a245daa07b8e3、adapter ca2f597a69fa4dfaa7cee957b2783dac296f8534、test 55101f06ff35254ca08bd4a3d6330bceae5997d2。ローカルDNS失敗のため原文手動転記・blob照合。連携経由書込み後3件一致確認。

## 資源
PC sizeof履歴784B（157同じ）、出力72B（既存64B設計に対し+8B、旧型同一ABI未測定）、追加画像0B、動的確保なし。anchor品質enum1個（通常4B、alignment別）。worst比較とstrict gate O(1)、最大15区間×二巡は157同じ。仮に追加100 cycles/出力・200Hz、240MHz×2で全体0.00417%（片core0.00833%）。実ESP32 ABI/CPU/OS/kernel負荷未測定。累積品質は再anchorなしでは劣化が残るため独立観測に基づく復旧条件が必要。

## 原典
- https://docs.m5stack.com/en/core/AtomS3R-CAM （公称240MHz dual core、2026-12-27確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a9afb8e4a20c5a97ae6b412ce90ff568315529cd/include/clone_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a9afb8e4a20c5a97ae6b412ce90ff568315529cd/include/clone_atomic_propagation.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/a9afb8e4a20c5a97ae6b412ce90ff568315529cd/research/157_gyro_thermal_history_cpp.md

## 次
実nominal kernelとbaseline同一C++比較、atomic/ingress/mailboxとanchor品質、epoch/rebase/旧ticket、同時欠測、CI/ESP32 build、実機ログ。実画像・実機なし。
