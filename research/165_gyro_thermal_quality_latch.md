# 165: 再開gap後の姿勢公開品質latchと旧snapshotの隔離

2026-12-28 JST。開始main cc42c160ee31c89a46b305556c4e16a9eede01db。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、161/164、実thermal history/live/owner rebase、live snapshot/publisher guardを確認。基本方針・本番・CIは変更しない。

## 問いと既存実装監査
164では停止ACK readyでも過去のgapが残り、新epochの次の区間が局所的に正常となる。158のthermal live outputはanchorの温度品質を継承するが、運動欠落を修復するものではない。既存CloneLiveSnapshotMailboxは世代順を自動検査せず、expectedEpoch=0も許す。lock下のコピーはその時点の値であり、コピー後のresetに対するleaseではない。161のrebaseはq/Pと累積品質を保存するため、新epoch/新revisionだけを理由に品質を復旧してはいけない。

## 独立契約モデル（実装候補ではなく思考実験）
tests/clone_thermal_quality_latch_model.js。軸の区分は重力に対する傾きと、別の有効な基準に対するheadingの2bit。絶対Yawを一般に得られるという意味ではない。gapで双方の連続性を失う。停止開始で先に公開無効化、明示的に証明した連続replayの場合だけ旧軸品質継承、未証明なら両軸無効。世代/epoch/revisionを照合して古い計算結果を拒否し、最新sampleでも既存gapを解除しない。無効な最新結果も公開し、古い成功値を残さない。静止確認済み重力再整列を仮定したtilt anchorは傾きのみ復旧。通常の相対画像回転はgap中の未観測headingを単独で復旧できない。独立方位基準を含む検証済みfull anchorのみ両軸の品質を再初期化する。現在のモデルは温度品質を全姿勢共通で保守的にstickyとし、tilt-onlyで温度品質を解除しない。位置の復旧は範囲外。証拠フラグは入力仮定であり、誤静止/磁気外乱/観測精度を検出する実装ではない。

連続性証明有無、追加gap、温度品質3種、anchor4種、証拠、anchor時刻、厳格/許容、age境界、旧結果到着順を全組合せ。V8 JSで 3456 条件、53857 checks PASS。局所的な正常だけで両軸を復旧する仮想方式の誤公開対象 1080 条件に対し、latchの両軸誤公開 0。傾きのみ有効 72、gap後full anchorによる両軸復旧 108、旧token拒否 3456、age超過拒否 1152。条件数は均等網羅の集計であって現場の故障確率ではない。旧tokenはownerが直列に処理する仮定。実RTOSの競合や古い値を保持した読者の制御入力は検証していない。

再現: node tests/clone_thermal_quality_latch_model.js（今回実行はV8、Node CLI未実行）。実C++、CI、実機は未実行。

## 資源・精度の試算
既存epoch/revision/timeの再利用を想定し、追加generation uint64_t、軸mask、温度品質、gate flagで論理11B、8B alignmentなら16B/owner候補。snapshot側generation+mask等も概算16B増（実sizeof未測定）。追加画像0B。1更新あたり固定比較/代入のみ、仮に200 cycles×400Hz/(2×240MHz)=0.0167%の全CPU相当（lock待機、実compiler、anchor/replay、OSを除外した仮定）。欠落期間に100deg/sで20ms回転すれば2deg相当の未知回転があり、後続の局所正常だけで誤差は消えない。重力のみのanchorではheadingが非可観測であり、full復旧の成立条件は別途評価する。

## 公開境界と次
停止開始から新snapshot公開まで同一ownerで直列化する。実task間ではstop ACK/park/timeoutとsnapshotの無効公開を明示的に同期する。旧tokenの拒否は既取得copyの取り消しではないため、制御側は利用直前にepoch/generation/期限を照合し、必要なら制御commitと無効化を同じ排他境界に置く。check後にresetが割り込むTOCTOUは照合のみでは消えない。generation飽和時はfail closed、再利用なし。次は161 C++回帰、latchのC++化と同時欠測/timeout/park/旧copy競合、センサFIFOの連続性証明、既存nominal kernel、CI/target build。今回実機未接続。

## 一次資料・固定参照
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （2026-12-28確認、240MHz dual core、BMI270/GC0308）
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/freertos.html （SMP概要、stable文書は対象の固定toolchainと同一版ではない）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cc42c160ee31c89a46b305556c4e16a9eede01db/include/clone_live_snapshot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cc42c160ee31c89a46b305556c4e16a9eede01db/include/clone_thermal_live_output.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/cc42c160ee31c89a46b305556c4e16a9eede01db/include/clone_thermal_owner_rebase.hpp
