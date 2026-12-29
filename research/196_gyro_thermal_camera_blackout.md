# 196: camera等のバースト負荷と姿勢利用の比較モデル
2026-12-29 JST。開始main 012b95d2c8ee6d4945089824270a9a33082b740d。README/AGENTS/PROJECT_POLICY/TINY_NN、索引、#195、実cross-core probe、platformioを確認。#195のpush runsはGitHub APIで0件（確認時点、成功・失敗不明）。既存#019/#051/#055はカメラ独立タスク・固定需要・画像走査、#195は別core位相。今回は平均負荷が同じでも集中・分散で期限達成が異なるかを分離する。

## モデル
producer 400Hz/40us、consumer 1kHz/100usの仮定。カメラ等の高優先度負荷を片coreの完全なCPUブラックアウトとして、2ms/100msまたは20us/1ms（どちらも片core2%、dual合計1%）とする。実際のカメラ処理時間ではない。最新releaseのみ実行し、開始前の負荷で古い枠はskip、開始後の負荷で処理は中断・再開する。producer完了でpublish、consumer開始でcapture、完了でcommit。publish同時刻はpublish優先。更新をまたぐconsumerはreplaced、残りをdeadlineで分類。lateは置換なしの期限超過のみ、重複計数しない。#195のcommit/consume/lockの詳細は省略。実機APIは期限切れをprepare/commitで拒否しうるため、lateは実コードのカウンタ対応ではない。
1s計測（前後100ms余裕）、producer phase 0..2250usとblackout phase 0..4750usを250us刻み、各200組。1条件1000 consumer枠、400 producer枠。整数us V8独立計算を実行、境界3件と各条件の枠保存、対照を確認。保存JSは同等のアルゴリズムをNode向けに記述（この回にNodeでのファイル実行は未実施）。

|条件|consumer期限内/200000|更新競合|skip|late（競合なし）|producer skip|単一1sの期限内 min..max|
|---|---:|---:|---:|---:|---:|---:|
|baseline|180000|20000|0|0|0|800..1000|
|core0-burst|180000|20000|0|0|0|790..1000|
|core1-burst|177750|19750|2500|0|0|780..990|
|core0-spread|180000|20000|0|0|0|800..1000|
|core1-spread|180000|20000|0|0|0|800..1000|
全条件で初期データ不足0。各試行のreleaseから完了までの最大値の合計など生集計は下記。合成結果のみで、実機の発生確率ではない。250us格子は100us窓・20us負荷を均一にサンプルしない。絶対率ではなく比較と反例に使用。実測では細かい位相、非周期ジッタと長時間を含める。
```json
[
  {
    "name": "baseline",
    "n": 200,
    "accepted": 180000,
    "late": 0,
    "replaced": 20000,
    "unavailable": 0,
    "skip": 0,
    "prodSkip": 0,
    "prodLate": 0,
    "maxResponse": 20000,
    "minAccepted": 800,
    "maxAccepted": 1000
  },
  {
    "name": "core0-burst",
    "n": 200,
    "accepted": 180000,
    "late": 0,
    "replaced": 20000,
    "unavailable": 0,
    "skip": 0,
    "prodSkip": 0,
    "prodLate": 0,
    "maxResponse": 20000,
    "minAccepted": 790,
    "maxAccepted": 1000
  },
  {
    "name": "core1-burst",
    "n": 200,
    "accepted": 177750,
    "late": 0,
    "replaced": 19750,
    "unavailable": 0,
    "skip": 2500,
    "prodSkip": 0,
    "prodLate": 0,
    "maxResponse": 95000,
    "minAccepted": 780,
    "maxAccepted": 990
  },
  {
    "name": "core0-spread",
    "n": 200,
    "accepted": 180000,
    "late": 0,
    "replaced": 20000,
    "unavailable": 0,
    "skip": 0,
    "prodSkip": 0,
    "prodLate": 0,
    "maxResponse": 20000,
    "minAccepted": 800,
    "maxAccepted": 1000
  },
  {
    "name": "core1-spread",
    "n": 200,
    "accepted": 180000,
    "late": 0,
    "replaced": 20000,
    "unavailable": 0,
    "skip": 0,
    "prodSkip": 0,
    "prodLate": 0,
    "maxResponse": 21000,
    "minAccepted": 800,
    "maxAccepted": 1000
  }
]
```

## 資源と実測への接続
- 仮定のCPU serviceはproducer 16ms/s、consumer 100ms/s、負荷20ms/s、dual全体6.8%（skipなしの場合、OS/ISR/待ち/コピー除外）。同じ平均CPUでも長い負荷でreleaseを失う。画像Y8 160x120は19200B/枚、10Hzで1回の全走査192kB/s、2回384kB/s（有効画素のみ。DMA/PSRAM転送/キャッシュ/stride別）。本モデルの負荷2msをこれらの帯域から推定したわけではない。
- 画像取得なし・カメラ取得のみ・同一フレームの共有走査を比較。GC0308の既存Y8/fb_count=1環境を起点、画像取得を姿勢spinlock外に配置し、driver buffer返却を保証。別camera task、同一core/反対coreを比較、priorityと実際のdriver core/ISR、release jitterも記録。カメラdriver内部DMA・PSRAM競合はCPU blackoutだけでは表せない。実機でcamera取得時間・CPU busy（待ちと分離）・FPS・画像欠落・利用期限達成を同時計測する。
- 既存#195は独立timer開始時刻でphaseが不定。releaseから処理開始までの遅延とcapture→commit区間を別に記録し、位相の実測値で層別化する。目標phaseだけで比較しない。カウンタは全releaseを分母にし、成功/late/reject/skipを排他的に報告。p95/p99用には固定ヒストグラム（例 16 bins × uint32_t × 4 metrics × 2 cores=512B、overflow bin、bin上限を報告）を候補とする。画像追加バッファはこのモデル/計測集計では0B、実cameraにはdriver/共有poolが必要。ヒストグラム実装とESP32 ABI/CPU時間は未測定。
- 精度については推定器を実行しない。角速度10rad/sで2msの未補償遅延は約1.146度の回転量（一定角速度の理論値、推定誤差とは異なる）。実機姿勢真値・物理出力の確認が必要。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html : task dispatch遅延、短いcallbackの推奨。
- https://github.com/espressif/esp32-camera/blob/master/README.md : PSRAM転送負荷、YUV/RGB、単一/複数bufferの制約（公開masterを閲覧、固定SDK実装とは区別、GC0308でJPEG前提にしない）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/012b95d2c8ee6d4945089824270a9a33082b740d/src/pose_use_cross_core.cpp : 比較対象の固定版。
次回: #195 CI再確認、固定ヒストグラムとphase観測を独立診断に実装し、既存camera取得を併用する比較envへ。今回ファームウェア・方針は変更しない。実機未接続。
