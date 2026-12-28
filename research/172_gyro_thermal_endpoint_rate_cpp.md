# 172: 温度補正済み端点角速度の実history accessor

2026-12-28 JST。開始main 103d9cd87cb732b53c8dea365443ea23928cba72。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、171、実history/live output/tilt/170外挿を確認。研究171の端点取得を実C++候補に進める。基本方針・本番・CIは変更しない。

## 実装と契約
CloneThermalGyroHistory::endpointRate はsingle-owner限定で最新ring標本にO(1)でアクセスする。要求epochと姿勢sampleUsの完全一致、now>=sampleUs、非zero温度期限、broken=false、温度観測あり、now-observed<=maxAge、3軸有限補正結果を要求。(raw - thermal) - residual の順序を160 rebaseおよびlive outputに合わせる。失敗時out不変。結果にepoch/sampleUs/observedUsとrate(rad/s)を含む。区間平均の流用、過去標本探索、動的確保はない。新規温度補正は端点に即時適用し、既存advanceの区間左保持は不変。

1標本だけのrebase seedも点観測として取得可能。既存latestTime/advanceの2点要求は維持する。端点取得成功は連続積分や姿勢復旧の証明ではない。zero-length replayのquality noneを温度freshの代わりに使わない。残差biasが同じpose/revision由来かはcaller責務。pose全軸、累積品質、revision/generation、gyro age、外挿予算、利用時の失効を別に検査する。古いoutを失敗後にも利用してはならない。外挿の呼出しや公開payloadとの統合は今回実施しない。

## ホスト実測（合成入力）
元headerのgit blob bf2dd43490b8b2bb87197abebb15993d442896f8を照合。変更後 b4b1779d3d470f10a2abe5b8778e3d2edeabd187、test 466215f8b09bc4ae433890a0a92ecf53d9330827。
g++ -std=c++11 -O2 -Wall -Wextra -pedantic -Iinclude tests/clone_thermal_endpoint_rate_host.cpp -o /tmp/endpoint && /tmp/endpoint
g++ -std=c++11 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/clone_thermal_endpoint_rate_host.cpp -o /tmp/endpoint_san && /tmp/endpoint_san
両方成功、cases=480 accepted=10 rejected=470 sizeof_endpoint=40 sizeof_history=784。
5 ring標本数(1/2/16/17/33)×2 broken×2 missing×8要求条件×3 age(0/100/101us)。100usは境界試験用の人工期限で実機推奨値ではない。全470拒否でout不変、10成功で3軸値と時刻一致。追加で空history、温度段差、zero-length callbackなし、rebase後旧epoch拒否・補正rate保存・1点seed、次標本broken拒否を確認。人工の正確に表現可能なrateによる局所機能検査であり、実センサ精度や採用率ではない。残差のrevision整合、長時間履歴gap後の累積品質、RTOS競合はこの試験で保証しない。

## 資源
既存history sizeof 784B不変（PC）、返却値40B（PC）、追加画像bufferなし、動的確保なし。末尾1点、6 float減算、3有限検査と固定回数の時刻比較。仮に1操作200 cycles、400Hzなら80000 cycles/s、240MHz片core0.0333%、2core全体0.0167%。これは仮定であり測定ではない。400Hzで40Bの結果は論理16kB/s、実copyやlock待ち、外挿処理は別。ESP32のsizeof・stack/cycle未測定。精度は171のモデルに依存し、今回RMSE新測定なし。

## 一次資料
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （2026-12-28確認、240MHz dual core、BMI270）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/103d9cd87cb732b53c8dea365443ea23928cba72/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/103d9cd87cb732b53c8dea365443ea23928cba72/include/clone_thermal_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/103d9cd87cb732b53c8dea365443ea23928cba72/include/clone_pose_extrapolation.hpp

次: 同時刻immutable pose/rate snapshotと品質latch接続、古いcopyの失効競合、170外挿のtarget時刻freshness再検査、161残存回帰・CI・target build/cycle・実機検証。実機未接続。
