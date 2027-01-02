# 299 単調時計下の期限拒否・追加観測再生と事前鮮度gate
2027-01-02 JST / V8合成モデル / 採用保留

## 問いと監査
開始main 99d11680e9480579e48c967004e5521cb1e90abc のREADME/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#294/#296/#298、BootCursorAtomic/BootEventRing/AsyncTilt/Tilt/BootAtomicState/BootPoseCommitPolicy/BootPoseValue/bootDeadlineを確認。#298は初回拒否576件の再試行時計を最後の観測まで戻したため実時間復旧率ではない。今回は固定期限で時計を戻さず、同一観測の再試行と新しい観測到着後の再試行を区別し、不要な再生を早期に避ける余地を評価する。実C++推定器の改変ではない。

## モデル
初期gyro時刻0（相対時間）、全イベントは有限値のgyro、時刻はp=1000/2500us間隔。accepted cursorは初期値、初回n=1..8件、追加m=0..8件、ring容量4/8/16、初回lag=0/2000/4800/6000us、試行間wait=0/500/2000us、再生時間c=50/150/300us/event、公開tail=100/500us、状態鮮度5000us、gyro鮮度20000us。各試行中はring不変。初回が期限拒否の場合のみretry、初回履歴消失は別分類。第2試行開始=max(初回再生終了+wait, 最終追加観測時刻)。m個の追加観測がその時点までにownerに届くという条件付きモデル（それ以降の未配送入力・実FIFO・到着分布はモデル化しない）。初回失敗ではtailは期限判定用予約時間であり実際の公開なし、再試行は初回再生終了以後。実行cは仮定、OS/lock待ち/前処理なし。上限20msの観測間隔違反・不正値はこのgridには含まない。

blind: 容量内なら全未commit観測を再生してから期限検査。gate: 同じ容量検査後、entry+tailが最新観測時刻+5000usを既に超えると再生しない。gateは許可の十分条件ではなく拒否の十分条件。最後に必ず従来の厳格再生/commitを通す設計候補。算術oracleは保持容量と age=(entry-last)+count*c+tail の比較。試験はV8で以下のrun関数を実際に実行。node tests/boot_monotonic_retry_budget.js で再現可能（node自体は未実行）。

## 結果
```json
{
  "totals": {
    "cases": 31104,
    "firstRejected": 12636,
    "firstAccepted": 13284,
    "firstHistoryLost": 5184,
    "recovered": 4817,
    "noNewRejected": 1404,
    "newRejected": 6415,
    "retryHistoryLost": 4380,
    "retryDeadline": 3439,
    "skipReplay": 2617,
    "skipEvents": 12996,
    "blindEvents": 59778,
    "gatedEvents": 46782,
    "maxReplay": 16,
    "checks": 25275
  },
  "rows": {
    "4": {
      "retries": 2484,
      "recovered": 214,
      "skipped": 415,
      "blindEvents": 2046,
      "gatedEvents": 898
    },
    "8": {
      "retries": 5076,
      "recovered": 1260,
      "skipped": 1014,
      "blindEvents": 14262,
      "gatedEvents": 9184
    },
    "16": {
      "retries": 5076,
      "recovered": 3343,
      "skipped": 1188,
      "blindEvents": 43470,
      "gatedEvents": 36700
    }
  }
}
```
初回期限拒否12636件のうち、同一観測1404件は復旧0、新規観測11232件は4817件復旧、6415件拒否。gate前後の許否は全再試行で一致、再生省略2617試行、12996イベント分、blind 59778→46782イベント（21.74%減）。履歴消失4380と期限拒否3439を区別。各容量の分母は初回期限拒否に条件付けたもので、同一分母ではなく実機発生確率でもない。物理姿勢精度を測定していない。

## 設計上の制約
同じ観測時刻・同じ鮮度/固定tail契約で、前回のcommit時点に既に期限拒否だったなら、その後の単調時計で再生をやり直しても成功しない。観測追加や契約変更が必要。一般のcommit_rejectedはepoch/revision/gap/clock異常を含み、同一cursorだけで一律抑制してはならない。前回より小さいtailなら同じ観測で回復し得る（age=4800, tail300→100us）。混在観測では最新accelによるstate時刻だけでなく実gyroの上限も必要（state24ms, gyro4ms, entry25ms, tail100usの反例）。gateはスケジューラの「この時点の公開を試さない」ヒントに限定し、厳格replayの診断を置換しない。不正入力・独立gap・上書きの検出と失効は別経路で常に行う。未知の入力の正しさはgateから保証できない。metadataのepoch/accepted範囲/実gyro時刻を確定し、並行更新の前後でstamp照合する必要あり。unsignedの加算overflowを避ける実C++では差分比較。深睡眠後esp_timer_get_timeがゼロに戻るためepochを更新する。

## 資源（仮定）
事前検査O(1)、画像バッファ0B、最新state/gyro時刻の管理にuint64_t×2=16Bを追加する場合の理論値（既存metadataを使えば増分0も候補）。実sizeof未測定。毎秒100回の再試行、grid平均の再生削減12996/12636=1.0285イベント/試行、150us/event一律なら節約約15.43ms/s、2core合計約0.771%（片core約1.54%）。この計算はgrid上の混合cに関係なく150usを再仮定した説明用外挿で、実測でも実負荷予測でもない。gate自体を100cycles/試行と置けば240MHz dual core合計約0.00208%。再生本体O(k)、最大16件で仮定50～300us/eventなら0.8～4.8ms。lock待ち/起床/計測は含まない。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/99d11680e9480579e48c967004e5521cb1e90abc/include
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual-core)
- https://docs.espressif.com/projects/esp-idf/en/v5.2/esp32s3/api-reference/system/esp_timer.html (us since initialization, deep sleep reset)
外部コード転用なし。Git直接接続はDNS失敗、GitHub API利用。

## 次
#298の実AsyncTiltを使う単調時計C++回帰（追加gyro/accel、実再生中の時間経過、tail可変、履歴上書き、gap/epoch/revision競合）と早期gateのmetadata契約、実owner統合、WCET、3D視覚慣性融合・特徴共有。C++/CI/ESP32/実機/物理精度未検証。基本方針・本番ファーム変更なし。
