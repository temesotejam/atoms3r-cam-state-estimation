# 230: 温度品質付きgyro履歴の1走査preflight
2026-12-31 JST / 開始main 58779071feb15d3e16d88d5323f5f33b34c79118

## 問いと設計
#229を温度補正付き履歴へ拡張して、既存の数値・温度品質・断絶・epoch契約を維持しながら、再伝播の区間数を一巡で事前取得できるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#228/#229、実温度・非温度headerを確認。
CloneThermalGyroHistory::preflight(epoch,start,end,maxGap,maxAge,requireFresh)を追加。成功時に正確なcallback区間数と全区間の最悪温度品質を返す。失敗時のcountは0、品質はnone（strict温度拒否のみ原因品質を返す）。ゼロ長は品質none、鮮度を証明しない。左端温度補正・区間右端でのage評価・補間・有限性を既存walkに委ねる。gap/sampleを温度拒否より優先する従来の判定順序を維持。advanceは新preflightと実walkの二巡を保持し、callback失敗時は適用済みprefixと全区間品質を返す。preflightは予約ではなく単一ownerで再検査する必要がある。既存本番呼出し側・目標は変更しない。

## ホスト結果
g++ Debian 14.2.0-19 x86-64/C++11。raw.githubusercontent.comのDNS失敗のためAPIから原文を転記、元blob b4b1779d3d470f10a2abe5b8778e3d2edeabd187 一致。新header 4d0acc247dcfe5534f0d843dc36d9ee81bbca1c2、test 62851b4ae42b93bd98bbc4ca61c0975dc0a5be49。
- g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_thermal_gyro_preflight_host.cpp -o /tmp/preflight230 && /tmp/preflight230
- g++ -std=c++11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/clone_thermal_gyro_preflight_host.cpp -o /tmp/preflight230san && /tmp/preflight230san
ローカルは同じ2ファイルを同一ディレクトリに配置。各実行14200320合成条件、独立区間重なり・品質oracleとpreflight/advance一致、88186許可、14112134拒否（うちstrict温度44474）、372082成功callback区間。大時刻2^55、空/1/2/16/20標本、epoch、部分/ゼロ長、温度欠損/保持/更新、age境界、gap/断絶を含む。追加境界: 上書き後stale、callback失敗のprefixと全区間stale、旧epoch拒否、有限入力のbias減算overflowがstrict温度より優先されcallbackなし。両ビルドPASS。採用率は合成条件であり実機ではない。旧実装との独立バイナリ比較・全既存回帰は未実施。#228-230をCI登録、開始mainのpush CI検索は0件、新CI未確認。

## 資源・限界
PC sizeof history=784B（#172と同じ）、結果12B、追加永続RAM・画像バッファ0B。count-only advanceをpreflightに置換した場合、16標本で最大区間訪問60→45（25%減）、実姿勢kernel最大15回は不変。O(N)。100 cycles/訪問、10Hz、240MHz dual-core、毎回最大長の仮定で60000→45000 cycles/s、全体CPU 0.0125→0.009375%、約6.25us/回の差。ただし温度品質検査と浮動小数点演算の単価は未測定、コンパイラによるnoop除去の影響もあり、実時間25%減とは言えない。advance単体は従来通り2走査でcount加算が増える可能性もある。呼出し側未移行のため実機改善は未確認。精度は一定raw rateの補正値と境界判定を検証しただけで3D姿勢精度・温度モデル実測ではない。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-31確認、240MHz dual-core、8MB PSRAM、GC0308最大30fps、英語版C126-CAM/V1B表記。実機リビジョン未確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/58779071feb15d3e16d88d5323f5f33b34c79118/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/58779071feb15d3e16d88d5323f5f33b34c79118/research/229_clone_gyro_preflight.md
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/58779071feb15d3e16d88d5323f5f33b34c79118/research/228_pose_visual_replay_budget_host.md

## 次
#228の候補を新preflightへ移行し、同条件の旧/新処理・温度品質・見積超過を比較。target cycleとWCET計測、owner確定・backlog/最低観測頻度、IMU事前積分の姿勢kernel削減へ進む。RTOS、実機負荷、実機精度、新CI未検証。基本方針は変更しない。
