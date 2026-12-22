# 054: 手動開始の定常1kHz probeと共通時計の計測窓
2026-12-23 JST。開始main bee46b35b5b21f28ed91e55363db98808ae4789d。README/AGENTS/PROJECT_POLICY/TINY_NN/索引/053とmain、camera、log、CIを確認。053のActions run 51158646856は18/18 jobs success（https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51158646856）。今回のビルド・実機は未確認。

## 問い
電源投入直後の負荷と、校正済みIMU・カメラ稼働時の負荷を分離できるか。従来はsetup時にprobe開始、カメラsetupだけでもdelay(500)が2回あり、さらに明示cによる静止初期化が必要。非同期ログ受信時刻を窓境界に使うと送信待ちと他coreの並び替えが混入する。

## 実装と原典
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html : 64bit microsecond timer。今回も同一esp_timer_get_time()時計を使用。ログ受信時刻は使用しない。
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html : task通知の仕様。053の通知・期限・priority1・4KiB stack・1024 iterations/jobをそのまま利用。
- https://github.com/espressif/esp32-camera : driver framebufferとPSRAMの注意。今回はドライバ/画像の追加変更なし。現行最新版の仕様を固定Arduino SDKの実装と同一と仮定しない。

新比較env imu-control-probe-manual / imu-camera-y8-robust-map-control-probe-manual。setupではprobeを起動しない。operatorが物理静止でc→asyncと正常ログ確認→p。pはIMU有効、asyncかつfresh、setup成功（combinedではcamera task作成成功）、未要求時のみ受理。cameraの実際の初期化成功・patch稼働はoperatorがログで確認する契約であり、自動保証ではない。失敗・再試行はreboot。計測中b/cは禁止（モード変化が記録された試験は不採用）。実際のprobe first_us/slotsを評価基準とする。従来起動時envは維持。比較ログにwindow_start_us/end_usを追加（IMU/timing, camera/shared, patch/grid/map/robust）。既存の間隔集計と推定アルゴリズムを変更しない。時刻は処理の集計境界でありセンサ取得真値ではない。サンプル間gapの最大は前窓から跨ぐ可能性、partial windowを正確に切り出せない。ログdrop/欠落、camera/patch failure、mode変化、ctrl_probe_final欠落/stop失敗を無効とする。連続する完全なsource窓を利用し、途中の不明なcountを0で埋めない。

## 定量評価・ホスト参照
対象10秒に対し、1秒窓10件が完全一致ならcount=100（10件/窓の仮定）。250ms位相ずれなら完全内包9窓+部分2窓、90〜110件、9〜11Hz。部分の件数を時間割合で按分して10Hzと断定しない。開始終了の境界は半開区間とするモデル。実際の診断カウンタは処理ループで区切られるので厳密な個別イベント時刻が必要な場合は別計測。tests/diagnostic_window_bounds.js は1,000位相×2 checksと欠落/重複/逆順等6 checks、計2006 checksをJSホスト実行済み。ソース窓を欠くとcomplete=false。これはモデル試験で、実ログparserやESP32動作の試験ではない。最大gapは部分窓を含む最大値を上界として扱い、正確なp99は取得不可。

追加画像RAM 0B、manual flags 2 bool（論理値、padding/実機static size未測定）、既存probe stack4KiBはp後のみ予約。起動条件の評価はコマンド時だけ。2個の64bit時計を最大8ログ/秒に追加、10進最大20桁ずつとキーで約77B/record以下、約616B/s以下の追加整形/TX（上界の概算、実測なし）。USB/queueへの実影響は要確認。1kHz負荷仮定は従来同様全体2.12〜5.52%（240MHz×2、通知等含む仮定）。姿勢精度・CPU余力は未測定。

## 次
新CI確認。実機ログで同じ定常窓を収集、必要なら自動ready gateと厳密event時刻集計を追加。client1独立画像処理の有界負荷（既存4slot/2client/driver fb1維持）とIMU事前の二重利用回避を次に検討。基本方針は変更しない。
