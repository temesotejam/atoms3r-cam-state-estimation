# 294 通常commit拒否後のIMUイベント連続性と有界再生
2027-01-02 JST / V8単軸合成思考実験 / 採用保留

## 問い
main a265748155a43c625558d6a2de63e9ef30b06cee のREADME/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#293およびboot_atomic_state、boot_pose_commit_policy、boot_replay_owner、boot_event_ring、boot_permit、async_imu、boot_pose_freshnessを確認。#293は通常commit拒否時にstate/revisionを維持する。従って拒否されたイベントがowner側で消費済みで次のイベントだけを古いstateへ渡すと、AsyncTilt::advanceの20ms上限以内でも角速度履歴が欠ける。時刻・qの整合性検査は履歴の完全性を保証しない。AsyncTilt::accelのfalseはadvance後にも起こるため、boolだけでイベント消費を判定できない（#279）。#168のcanonical全標本処理前提、#280-283の再生境界、#289-293の欠測/鮮度管理と区別し、今回は通常commit拒否後の再試行の容量と期限を評価する。

## モデルと結果
tests/boot_normal_reject_replay.js（V8で同じ関数を実行）。初期gyro=0deg/s、既にcommitした時刻を相対0とし、r=1..8回連続拒否の後の1回の試行を評価。周期1/2.5/5ms、容量1/2/4/8/16、イベント処理50/150/300us、試行開始lag=0/3/4.8ms、tail=100us、4種の単軸角速度系列（200、交互±300、50i、-200deg/s）、最初のイベント物理欠落有無。単軸ZOHで評価し、姿勢/gyro鮮度は最新イベント同時刻なので5ms制約が支配。時刻上限20msを各伝播に適用。拒否原因自体の分布は仮定せず、試行中に新規イベントが割込まない単一owner・独立連番を仮定。oracleは全連番存在、容量、期限の算術条件と全区間角度和。実AsyncTiltの浮動小数点/加速度補正ではない。
結果: {"cases":8640,"accepted":1356,"wrongSkip":2240,"skipOk":2520,"physicalSkip":2520,"overflow":2268,"late":696,"maxErr":3.5,"physical":4320,"maxReplay":9,"rows":{"1":{"cases":864,"ok":0},"2":{"cases":864,"ok":84},"4":{"cases":864,"ok":228},"8":{"cases":864,"ok":492},"16":{"cases":864,"ok":552}}}
全8640条件でoracle許否一致、再生許可1356件の角度和一致。物理欠落なしで単純skipを許す2520件のうち角度差非zero 2240件、最大3.500deg。物理欠落を無視する単純skipは2520件を許す。欠測で復旧を許可しない4320件、容量不足2268件、期限不足696件。各件数は同一合成グリッドであり発生確率ではない。即時gap/reinit方式はこの試行では復旧0件（再初期化時間未モデル化）。

容量別（物理欠落なし、各864条件）:
- 1 slots: 0/864
- 2 slots: 84/864
- 4 slots: 228/864
- 8 slots: 492/864
- 16 slots: 552/864

## 設計候補と資源
単一ownerでaccepted cursorとstateを同時にcommit。拒否時には入力を捨てず、次の試行でaccepted cursor直後から再生。独立ingress末尾と世代を照合。物理gap、未commit範囲の上書き、時刻逆行/連番異常はgapを通知し、再初期化まで公開無効。期限不足だけなら有界queueに保持し読取鮮度で失効、予算切れ時に無制限再試行しない。別のcommitが既に当該イベントを含む場合は旧revision拒否を物理gapと混同しない。gap/ACK/reset競合とpermitを単一lockで検証する実装は次回以降。公開済み値は点時刻の値であり使用時までのleaseではない。別案はcanonical状態を全イベントで更新し、公開の期限を独立管理（#168関連）。新しいcanonical状態からの誤公開防止を別途証明する必要あり。
#281 PC計測のring32=1072B、64=2096Bからslot32B・固定48Bの外挿で N=8は304B、16は560B（ESP32実sizeof未測定）。既存リングを再利用可能かは寿命を要監査。画像追加0B。再生はO(n)、1.4kevent/sで各150usを1回処理する基準は2core合計10.5%、追加再生100event/sなら0.75%（240MHz両コア時間換算）。例: 1kHzで4回拒否後5イベント再生、150us/event、lag1ms、tail100usなら最新観測から1.85ms、追加4イベント600us。実際の遅延・WCET・再試行頻度は未測定。200deg/sで4件skipは0.8degの差となる仮定例。
## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/a265748155a43c625558d6a2de63e9ef30b06cee/include
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core）
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/esp_timer.html （共通ホスト時計、物理sample時刻とは区別）
## 次
実C++11 ownerでnormal拒否とaccepted cursorの一体更新、旧revision/epoch/gap/ACKの競合検証、加速度falseを含む実AsyncTilt全イベント再生、実boot permit接続。物理FIFO時刻/WCET、3D視覚慣性融合・特徴共有も残る。今回C++/CI/ESP32/実機/姿勢実精度未検証。本番ファームと基本方針変更なし。
