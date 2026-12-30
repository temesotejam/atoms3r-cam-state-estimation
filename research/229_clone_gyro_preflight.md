# 229: 実gyro履歴の1走査preflight API
2026-12-31 JST / 開始main 512558a9e18b41feac36177ddbd5cce5d5336548

## 問い
#228の count-only advance は事前検査と空callbackの実行で2走査し、実replayも2走査する。数値検査・gap/epoch契約を維持して count を1走査にできるか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引の関連項目、#228/#157、実非温度・温度履歴を確認した。

## 変更
CloneGyroHistory に preflight(epoch,start,end,maxGap) を追加。成功時のみ正確なcallback区間数を返す。部分区間も1回、ゼロ長は0、失敗は0。advance と rangeStatus を共有し判定の優先順位を維持。walk の補間と有限性検査を省略しない。既存advanceは二巡とapply失敗時のprefix契約を維持。事前検査の結果は予約・ticketではなく、履歴更新やepoch変更後は再検査する。単一ownerの前提は不変。既存本番の呼出し側、#228の基準test、基本方針は変更しない。

温度履歴（blob b4b1779d3d470f10a2abe5b8778e3d2edeabd187）には全要求区間の最悪品質、strict時のstale/missing拒否、左端温度補正、有限性検査があり、非温度のcountだけでは代用不能。次回はこの品質契約を保持したpreflightを追加する。#228の実owner予算管理への接続は別作業。

## ホスト回帰
g++ Debian 14.2.0-19 / C++11、基準headerの転記blob cfaa07070c1a7eaca8fa969a060c884228782940 と一致。新header d9e5af2c913e5ae7c543e2b4d95fe4794ed9b9e6、test c04e20df99040dc1fae9481e863a8e5967a54645。
- g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_gyro_preflight_host.cpp -o /tmp/preflight229 && /tmp/preflight229
- g++ -std=c++11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/clone_gyro_preflight_host.cpp -o /tmp/preflight229san && /tmp/preflight229san

両方PASS。同一591680条件を各実行（大きな時刻2^55 us、空/1/2/16/20標本、上書き、epoch、逆順/部分/ゼロ長、断絶、maxGap境界）。独立区間重なりoracleとpreflight/advanceを比較。7370許可、584310棄却、34218成功callback区間。拒否時callback 0、reached=start、count=0、許可時covered=end-start。追加境界試験: preflight後の上書きでstale、3番目callback失敗のreached、reset後旧epoch拒否。合成入力のため採用率ではない。一定角速度のテストであり非有限中間値の生成やSO3姿勢誤差・既存全回帰は未検証。

## 資源
PC sizeof history 400B（#228と同じ）、result 8B、永続追加RAM/画像バッファ0B。16標本で最大60→45区間訪問（4→3走査、25%減）。補正kernelの最大15回は不変。O(N)のまま。1訪問100 cycles、240MHz dual-core、10Hzかつ毎回最大長の仮定では60000→45000 cycles/s、全体0.0125→0.009375%、1回あたり6.25us相当の削減。これは訪問単価を等しいと仮定した部分試算であり、実際のコンパイラ最適化やnoopの除去、PSRAM/OS/時計/姿勢kernelを含まない。実時間が25%減る保証はない。現呼出し側は未移行なのでこの削減はまだ実機で有効ではない。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （2026-12-31確認、公称240MHz dual-core、GC0308最大30fps）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/512558a9e18b41feac36177ddbd5cce5d5336548/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/512558a9e18b41feac36177ddbd5cce5d5336548/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/512558a9e18b41feac36177ddbd5cce5d5336548/research/228_pose_visual_replay_budget_host.md

## 次
温度品質付きpreflight、#228候補との同条件比較・CI登録、targetで各段階のcycleと最悪実行時間を測る、ownerの候補確定・backlog/最低観測頻度・延期取消を統合。#228のpush CI検索結果0件。新CI・実機・RTOS・姿勢精度・CPU時間は未検証。基本方針は変更しない。
