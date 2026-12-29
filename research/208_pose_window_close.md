# 208 末尾・完全欠落窓の明示closeと有界catch-up
2026-12-30 JST / 開始main 67670b5ca579845595c078a1fc93f6ffa26a84d5

## 入力とCI
README/AGENTS/PROJECT_POLICY/TINY_NN、research索引、#207、実pose_probe_telemetry.hpp/pose_window_split.hppを確認。#207 CI run 52584451739 の取得先頭30 jobsすべてsuccess、telemetry camera env 162709564894 / 162709565274 とも成功。総job数はこのAPIの1ページだけでは確定しない。
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52584451739

## 問いと提案
現行splitは最後のslotのrecordでのみ公開するため、末尾枠が欠落した窓は未公開になる。次窓の最初のrecordで旧集計がclearされ、全欠落窓も個別の欠落数が復元できない。新候補は単一writerがadvance(targetWindow)で過去窓を明示closeし、最後のslotの従来auto-closeも残す。既存実装の変更ではなく独立モデル。
1. 旧窓の記録を確定してからcloseする。時刻境界だけを見て別taskがcloseしてはならない。処理中のlate completionと欠落を混同するため。次slotへの前進時、またはproducer退役後の最終closeが候補。
2. 複数窓を飛ばす場合、部分窓の集計と完全欠落窓数を累積し、最新の閉じた窓だけ公開。全窓の履歴を保存する仕様ではない。古いslotの再記録は拒否し状態を変えない。読者は期待窓ID不一致/未公開を不健全または不明として扱う。
3. 100ms窓、400Hz/1kHzの有限runを前提。既存2047窓上限の延長はしない。追加timer、mutex、画像bufferは提案しない。producer停止中はclose公開できないため、reader側の時刻・窓ID検査は必須。CPUが止まっても100msちょうどに公開される保証はない。

一次資料: ESP-IDF v4.4 ESP Timerの遅延callback・skip設定と64bit us時計を確認 https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html 。外部コード転用なし。

## 合成モデル（V8実行）
tests/pose_window_close_model.js のexperiment関数を実行。4枠×6状態（未記録/late/reject/unknown/stale/fresh）全1296条件、間隔0/1/2/7/49窓の組合せ。期待値は独立した直接分類。結果:
{
  "conditions": 6480,
  "checks": 130474,
  "oldUnreported": 1080,
  "newUnreported": 0,
  "fullGaps": 76464,
  "maxPublications": 3,
  "jump": {
    "open": 49,
    "next": 4900,
    "latest": {
      "w": 48,
      "missing": 100,
      "late": 0,
      "reject": 0,
      "unknown": 0,
      "stale": 0,
      "fresh": 0
    },
    "closed": 49,
    "missing": 4898,
    "late": 1,
    "writes": 1,
    "ops": 1
  },
  "auto": {
    "open": 2,
    "next": 4,
    "latest": {
      "w": 1,
      "missing": 1,
      "late": 1,
      "reject": 0,
      "unknown": 0,
      "stale": 0,
      "fresh": 0
    },
    "closed": 2,
    "missing": 2,
    "late": 1,
    "writes": 2,
    "ops": 2
  }
}

旧方式の末尾欠落による未公開 1080 → 明示close後 0（6480合成条件。実機率ではない）。49窓飛びで4900枠中4898欠落・late1を集計し、公開は1回。通常close後の重複closeはno-op。遅れて届く旧slotは再記録不可。未公開期間は残る。実際のthread、原子命令、クロック、物理観測精度、Node.js CLIは未検証。

## 資源試算
固定5分類なのでadvanceの計算量O(1)（飛ばした窓数非依存）。C++候補でopen/next既存情報を利用、closed/missing/late等の累積3～4 uint32_t追加を仮定して12～16B/worker、2 worker 24～32B。既存2word公開を利用する場合は追加画像0B、1 closeで最大2 atomic store、100ms×2 workerで通常最大40 store/s。追加close 100～400 cyclesを仮定し20 close/s / 480MHz = 0.00042～0.00167%（既存record処理、read、OS、cache競合除外、測定ではない）。実際のC++ ABI/RAMは未確認。精度は変更しない。

## 次
既存split互換のC++実装と、close前のin-flight/停止ACK、遅延recordの帰属、同一clockのreader期限検査、累積counter/窓IDの長時間対策を回帰。#207 telemetryオン/オフ実機比較、最低視覚観測頻度・lease・camera reader負荷制御は継続課題。基本方針・本番firmware変更なし。実機未接続。
