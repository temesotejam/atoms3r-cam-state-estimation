# 205 期限・品質分離の固定容量C++11実装
2026-12-30 JST / 開始main 154d927969cbe58bb07db5f963a8a8ac3d28a456

## 問い
#204の独立timing/quality wordは、実C++で異なる窓の読取を安全に拒否できるか。README/AGENTS/PROJECT_POLICY/TINY_NN・最新索引・#204モデル・旧feedbackを確認。前回main SHAのpush workflowは検索結果0件（CI成功未確認）。
一次資料: C++公開草案N3337 [atomics.order] https://timsong-cpp.github.io/cppwp/n3337/atomics.order 、前回モデル https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/154d927969cbe58bb07db5f963a8a8ac3d28a456/tests/pose_window_split_model.js 。外部コード転用なし。

## 実装
include/pose_window_split.hpp: 単一writer・複数reader、32bit atomic×2、局所5累積count。#204と同じ11bit非再利用窓ID、7bit count、2〜127予定slot、最大2047窓。timingが一致する場合だけ期限情報を返し、qualityが別IDまたはcount不整合ならquality=false。欠落末尾は報告なし。期限内の論理棄却はhealthyを壊さない。lateは論理成否に関係なく分類する。relaxedは異なるword間の可視順序を保証しないが、同一IDは単一runで不変であるため別窓を混ぜない。最新wordを必ず読む保証はなく、読取直後の状態更新・現在時刻・実行期限・必須処理予約は別ゲートが必要。非atomic局所countはwriter以外から読まない。寿命中reset禁止。診断専用候補で本番未接続。

## ホスト実測
g++ C++11 -O2 -Wall -Wextra -Werror -pthread、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer で実行。各1512列挙（3/4枠の6状態）、48 word混合、204700 writer record、200000並行query、最大窓・重複・範囲外・異常count検査 PASS。通常の並行読取でtiming 75/quality 73、sanitizer実行で90/90が一致IDを観測、受理した値の不一致0。残りは一致IDなしで未知。件数はスケジューリング依存、網羅的メモリモデル検証・TSanではない。PC sizeof 32B/worker、lockFree true。実行したファイルのgit blob SHAはheader 1c3732fd35f97109c8f5b218948f2f99651691aa、test 9c28c0f21ec4db85b12c637eb97f16aecc064c9e。GitHub読取と一致を確認。

## 資源・制約
2 worker計64B（PC実測から計算）、旧24B比+40B、画像0B、heapなし。局所record最大5回increment＋窓末尾2 store、read 2 load。400+1000Hz、10Hzで両worker readなら record 1400/s、store 40/s、load 40/s。各操作50〜200cycle仮定の粗い試算は74000〜296000cycle/s、dual 240MHz合計0.0154〜0.0617%。ESP32-S3のABI/lock-free/WCET未測定。姿勢精度向上を示す試験ではない。100ms窓で204.7秒まで、長時間は非再利用IDか退役付きepochが必要。CI登録、新CI結果・ESP32実行・RTOS接続・実機性能未確認。
次回: target atomic lock-freeと逆アセンブル、既存診断を残したtelemetry-only接続、共通slotと実clockの全経路確認。最低視覚頻度・leaseと長時間epochは独立検討。
