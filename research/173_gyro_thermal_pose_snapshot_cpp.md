# 173: 同時刻pose/rate snapshotと厳格な利用時検証のC++候補

2026-12-28 JST。開始main ac6c871bef48559fb6eb04f9d36d0bfa47c353af。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、167/168/172、実history/live output/latch/外挿を確認。今回は既存のexact-current-ticket経路に限って172の端点取得と170の外挿を接続する。167保持・168独立完了方式、本番、CI、基本方針は変更しない。

## 問いと実装
温度が捕捉時にfreshでも、consumerの利用時には期限超過し得る。pose時刻だけでなく端点温度の観測時刻、捕捉時刻、元のgyro/温度期限を保存し、利用時に両方を検査する。新温度補正を区間積分へ遡及適用しない。buildThermalPoseSnapshotは既存makeCloneThermalLiveOutputとendpointRateへ同じ残差biasを渡し、同一ticketのepoch/revision/sample、厳格温度品質、有限かつほぼ単位normの姿勢を確認する。単一owner内で呼ぶ。元のanchor/residualがticketに属することは依然caller責務。buildはlatchを変更しない。ownerは実nominal payloadに対応するpublishを行い、予測候補の生成失敗だけで元姿勢の無効を意味しない。成功snapshotは値コピー後不変として扱う（C++型自体はmutable）。複数異なるpayloadへの同一ticket再使用を構造的には禁止していない。

predictThermalPoseSnapshotは利用時刻で元のticket/full axes/strict品質、gyro/温度age、捕捉時刻を再照合し、170の外挿誤差予算を適用する。出力にも元ticketとsource/target時刻を残す。失敗時out不変、失敗後の古いout再利用は禁止。現在ticketのみ許容するため通常advanceでも旧copyを棄却する。保持の可用率向上はまだない。別coreの直接アクセスや制御commitとの原子性は保証しない。失効通知前の物理欠測や実センサ精度も対象外。

## ホスト実測（合成）
5依存headerをGitHubから取得した内容に復元、git hash-objectで元blobと完全一致を確認: tilt 94f05cf1b9e693500867fb9caddfbe74885fafbd、history b4b1779d3d470f10a2abe5b8778e3d2edeabd187、live ca2f597a69fa4dfaa7cee957b2783dac296f8534、latch eb82aa44f6166447d717c36f3294b94d1c385502、extrapolation 5653ecf6a6c15917ae7cfb4e416cba74698ddd00。
新header blob 71f8089b0671bcfaa4e3abdec78628d78dc1896d、test 8d3e54675fea7f4523280b06b4e2027f03ab19b4。両方GitHub mainから再取得し一致確認。
g++ -std=c++11 -O2 -Wall -Wextra -pedantic -Iinclude tests/clone_thermal_pose_snapshot_host.cpp -o /tmp/snapshot173 && /tmp/snapshot173
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/clone_thermal_pose_snapshot_host.cpp -o /tmp/snapshot173san && /tmp/snapshot173san
両実行で cases=336 accepted=4 rejected=332 snapshot=96 prediction=72、assert全通過。7 capture条件（fresh温度/期限境界/欠測/誤revision/誤sample/非有限bias/古い累積品質）×8 event（通常/未公開/失敗/advance/gap/rebase/anchor/温度悪化advance）×6 delay（0/99/100/101/200/201us）。正常温度100us境界は受理、101usで棄却。捕捉時点で期限境界の温度はdelay=0のみ受理。温度段差の端点補正3軸一致、予測ticket/時刻、失敗時sentinel不変、逆行時刻、誤差予算棄却も確認。4/336は故意に異常を多くした合成条件で実採用率ではない。100/200usは人工境界値、実機推奨値ではない。gyro期限の単独失効は温度期限が短く覆い隠すためこの試験では独立に分離していない。stepはテスト専用の170近似で、実nominal kernel/実姿勢精度の評価ではない。

## 資源・精度
PC sizeof snapshot 96B、tagged prediction 72B、両方同時保持168B（stack/lock/既存live作業領域別）。追加画像bufferなし、動的確保なし。build全体は既存history replay O(n)、最大16標本/15区間、事前走査も含む。今回追加のendpoint/検査/copyはO(1)、既存live生成を置き換える想定であり二重replayを許容する負荷見積りではない。read検査と170外挿はO(1)、平方根1回。400Hzの96B snapshot生成と1kHzの96B読取なら論理134.4kB/s（予測結果別、実memory trafficではない）。仮に追加build 300 cycles、read+外挿800 cyclesなら920000 cycles/s、240MHz片core0.383%、2core全体0.192%。仮定値、既存replay・排他待ち・他タスク・実ABIは含まない。新規RMSE実測なし。温度観測のageだけで補正精度を保証せず、170のB/A上限を実同定する必要がある。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-28確認、240MHz dual core、BMI270）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ac6c871bef48559fb6eb04f9d36d0bfa47c353af/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ac6c871bef48559fb6eb04f9d36d0bfa47c353af/include/clone_thermal_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ac6c871bef48559fb6eb04f9d36d0bfa47c353af/include/clone_thermal_quality_latch.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/ac6c871bef48559fb6eb04f9d36d0bfa47c353af/include/clone_pose_extrapolation.hpp

次: 161残存回帰、gyro期限単独・partial axis・同一ticket payload所有権の追加回帰、167保持APIの失敗barrier（通常advanceで失敗が消え古い値が復活しない契約）、owner/RTOS同期・利用時commit・CI/ESP32 build/cycle・実機検証。今回実機未接続、CI未実施。
