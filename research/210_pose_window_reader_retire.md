# 210 reader時計による鮮度判定と単一owner退役契約
2026-12-30 JST / 開始main b1c40e3d234055d1a73165f67c44f20a5a66f39c

## 問い
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#208/#209、実close/split/telemetryと#209 headを確認。#209 close blob 8d3bd3cb7b2a24bd0ebe939735b1188dd61abf7e（#209記載値）、split blob 1c3732fd35f97109c8f5b218948f2f99651691aa。#209最終commitへのpush run照会は空配列（CI結果未確認）。単一writerのadvance(target)がin-flight slotを失わない条件と、停止したwriterの最後のhealthyをreaderが再利用しない条件を検討する。実機の時刻・精度・負荷は測定しない。

## 提案と限界
100ms窓、共通単調us時計、有限run 2047窓、再初期化なし。readerは読み出し前後に時計とactive状態を観測し、両時計が同じ有効な現行窓k (1 <= k < 2047) に属し、直前窓k-1のtimingがhealthyの場合だけ追加画像処理の候補とする。未来/古い/未公開ID、時計逆行、境界またぎ、停止状態、run外は拒否する。quality/観測鮮度は別判定。窓確定が遅い場合にk-2へfallbackしない。許可時の集計窓末端からの経過は0〜99999us、窓内最古slotからは最大約200ms。観測そのもののageや現時点のdeadline達成を保証しない。最初の100msと終了後は許可なし。
停止要求は退役ACKではない。新規slot開始を止め、単一ownerだけが開始済みslotを記録または明示放棄してからadvanceし、最後にrelease ACKを公開する。supervisorはacquireでACKを確認してからowner専用カウンタを参照する。readerの寿命終了も別に同期してから再構築する。停止要求と実行中slotの開始を直列化する契約が必要。別taskからadvanceしない。停止が観測されない競合や、最終検査から画像処理開始/効果までのTOCTOUは未解決。2word relaxed readや二重時刻検査だけでleaseを保証しない。処理chunk上限、最終admission、epoch/restart、最低視覚観測頻度を別途検討する。

一次資料: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （us時計、callback遅延）、https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html （esp_timer_get_time、deep sleepで時刻リセット、現行版stopの非preempt性。現行版APIを旧SDKで利用可能とは仮定しない）。外部コード転用なし。

## V8合成モデル
tests/pose_window_retire_model.js experiment() をV8で実行（保存blob 2cdf727387bd95f49f794313d6eb4c276c836a80）。16×16時刻組、7報告ID、2×2×2状態で14336条件、独立区間oracleと全一致。21許可、healthyのみの比較基準では7147条件を誤許可（境界またぎ2604、inactive5376、古いID1664は重複する。無効・逆行時刻を含む意図的な反例集合で実機率ではない）。許可最大age99999us。停止要求9時刻×完了7時刻×dispatch遅延3=189条件、最後のslotを97ms開始・100ms期限と仮定。要求時close/ACKの比較基準で49条件が完了前（うち45はlate completionをmissing扱い）。ownerが完了後にclose/ACKする構成では時系列契約違反0（構成上の結果であり並行処理実装の証明ではない）。境界一致時は要求を先に処理する仮定、完了不能/放棄/再起動/atomic memory order/RTOSの競合は未検証。Node CLIは未実行。

## 資源試算
既存clock/run開始時刻を再利用する場合、reader永続RAM追加0B、active/ACKを新規32bit atomic一個ずつで保持なら最大8B/worker、2worker最大16B（ABI未確認）。画像buffer0B、O(1)の時刻比較/整数除算/状態確認、reader 10Hz×2workerで20 query/s、時計2回を含む1 query 100〜600 cycles仮定ならdual 480MHzで0.00042〜0.00250%（OS、cache、lease、実際の64bit除算や時計コストを測定していない）。姿勢精度改善なし。厳格な境界判定は一時的な処理抑制を増やし得るので観測欠落率とのトレードオフを実機比較する。

## 次
実closeを使うC++11 reader/owner状態遷移回帰（停止中・in-flight・明示放棄、release/acquire ACK、長時間epoch、有限run）を追加し、#207のtelemetry-only比較を壊さず統合する。画像開始/leaseの期限と観測頻度を別ゲート化。基本方針・本番firmware不変。実機未接続。
