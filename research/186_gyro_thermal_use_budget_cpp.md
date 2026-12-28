# 186: 誤差予算変更をまたぐ保持予測の利用時C++数値ゲート

2026-12-29 JST。開始main 8f051b0766389fa6e4fec4c6e6d5e6cc7f9118fd。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#185/#170、実retained pose/slot/owner lifetime/snapshot/外挿/tiltおよび179試験を確認。#185のC++化のうち、誤差上限の更新をまたぐ場合の数値ゲートを先に独立実装。本番、既存header、CI、基本方針は不変。

## 問いと反例
予測時のaddedBoundに利用遅延dの誤差だけを加えると、予測後にrateErrorやaccelerationの上限を増やした場合、元の外挿区間hの過小評価を残す。例: rate=0、h=10ms、d=0、元e=A=0、現在e=1rad/s、reserve=.0001rad、許容.005rad。従来の計算は.0001radで受理するが、新しい上限下で真の追加誤差は.01radになり得る。予測の受理時に用いたbudgetを不変の信頼済み情報として保持する必要がある。

## 候補
clone_pose_use_budget.hpp の poseUseBound は実PoseExtrapolation/Budget/Vec3を使用する。元と現在のe,A,reserveは最大、許容角とmaxAgeは双方を満たす。L1回転量a=||rate*h||1、w=||rate||1として、base=reserve+h*(e+A*h/2)+a^3/12、bound=max(base,予測時addedBound)+d*(w+e+A*(h+d/2))。元区間から再評価し、元のaddedBoundも減らさない。初期姿勢誤差は含まない。h+dの期限、時刻順序、小角領域、有限性、四元数ノルムを検査。失敗時out不変。float reserveは厳密丸め保証ではない。

元budget、予測、同じ保持標本の補正rateが正しく結び付けられていることが前提。現在owner/保持ticket/thermal鮮度の再照合や物理出力commitの排他を実装したわけではない。予測への任意の改変を認証するものでもない。新しい上限が過去区間にも成立するとの保守的仮定。緩和後に元のbudgetを捨てる最適化は採用しない。

## ホスト検証
実clone_pose_extrapolation.hpp blob 5653ecf6a6c15917ae7cfb4e416cba74698ddd00 と tilt.hpp blob 94f05cf1b9e693500867fb9caddfbe74885fafbd を連携原文から転記しgit hash-object一致。ローカルgit接続はDNS失敗。
- g++ (Debian 14.2.0-19) -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/clone_pose_use_budget_host.cpp -o /tmp/ase186test && /tmp/ase186test
- g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Iinclude tests/clone_pose_use_budget_host.cpp -o /tmp/ase186san && /tmp/ase186san
両方PASS、同一出力:
```
cases=7776 issued=7776 accepted=4729 truthChecks=31104 naiveUnsafe=332 prevented=332 minMargin=9.99949081e-05 budget=24 output=40
```
3速度×3方向×4h×4d×3e×3A×3許容×2期限、同軸の角速度誤差/加速度4極端をdouble解析角で比較。誤差上限は合成oracle、固定軸運動（複数の3D方向）で非可換3D軌道ではない。332件は旧予算のままbaseを使う対照の誤受理で、実機発生率ではない。ゼロ遅延変更、NaN、異なるsource、逆行、UINT64_MAX境界も検査。許容角・reserveの変更全組合せは未試験。

## 資源
PC sizeof budget24B、prediction40B。既存72B tagged predictionに発行budgetを同梱するなら+24B（アラインメントは実構造体要測定）。共有の不変policy ID方式なら別途寿命管理が必要。数値関数自体は永続RAM/画像バッファ/heap追加0、O(1)、sqrt/trigなし。追加500cycle/回と仮定すると1kHz/240MHzで片core0.2083%、2core全体0.1042%。実測でなくlock待ち/コピー/actuator/OSを含まない。実FPUコード生成・stack・cycle測定は必要。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8f051b0766389fa6e4fec4c6e6d5e6cc7f9118fd/include/clone_pose_extrapolation.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8f051b0766389fa6e4fec4c6e6d5e6cc7f9118fd/include/clone_thermal_retained_pose.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8f051b0766389fa6e4fec4c6e6d5e6cc7f9118fd/research/185_gyro_thermal_prediction_use.md
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html （SMP短い排他、2026-12-29確認。対象固定SDK照合未実施）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （公称クロック、以前の仕様確認）

次: 発行budgetの信頼済みenvelope化、実retained slot/ticket/owner型による利用認可統合、短いcommitの線形化、183 park/queue退役、161回帰、CI/ESP32ビルド/実機。今回は実外挿型による数値ゲートのホスト回帰のみ。実snapshot統合、並行実行、実機は未検証。
