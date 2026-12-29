# 203 姿勢期限feedbackの窓ID付き32bit mailboxと過剰抑制の反例
2026-12-29 JST / 開始main 1fc7fcd813e8fb099f8b04ad436305a7cf17ae52

## 問い・確認
#202の100ms feedbackを、姿勢タスクに共有mutex・待機・通知送信を追加せず受け渡せるか。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#195/#202、pose_camera_load.hpp、pose_use_cross_core.cpp、platformio/CIを確認。既存workerは絶対slot k、release/deadline、finish、okを持つが終了後の集計のみ。カメラ通知は画像公開の起床ヒントであり姿勢feedbackには流用しない。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/freertos.html — task affinity/通知と待機、通知indexの契約。
- https://en.cppreference.com/cpp/atomic/atomic/load — C++11 atomic load、memory order。
- https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2023/n4928.pdf — WG21 draft、[intro.races] / [atomics.order] / [atomics.lockfree]（参照先、コード転用なし）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/1fc7fcd813e8fb099f8b04ad436305a7cf17ae52/research/195_gyro_thermal_cross_core_probe.md — 合成位相反例の基準。

## C++候補と契約
PoseWindowFeedback<Ticks,Windows> を各姿勢workerが単独で所有。100ms窓にproducer40、consumer100予定slot、5秒なら50窓。record(k,onTime)は結果確定後・姿勢lock外で呼ぶ。32bit nextとgoodをwriter局所に保持、重複/逆順/範囲外を拒否、slotを飛ばしてもgood数不足として扱う。最終slotが記録された時だけ、窓ID+1（上位31bit）と全slot成功bitを1個のatomic uint32_tに書く。未初期化0、欠落/期限外/不一致は不許可。最終slot自体が欠落なら報告なし。中間の全欠落窓を埋めるループは不要。次の完全窓で回復できる。runは有限・単一writer・共通slot epoch、同一オブジェクト再初期化/ID再利用なし。
画像側は現在窓wを共通時計から計算し、両reportが厳密にw-1の健全報告である場合のみhealthyとする。2回の独立loadでも報告は窓ごとに不変、異なる窓の混合を許さない。atomic内に全共有情報があり他payloadの公開を行わないためrelaxedで足りる。reportの早期/遅延公開や上書きはfalse negativeを許容。時刻は呼出側責務であり過去のwを再利用してはならない。chunk開始直前に現在窓・残り時間・lease期限を再検査し、停止/期限超過時は処理しない。起動窓0は任意処理不許可（#202初期cap4との差）。必須視覚観測は別契約。lockFree()はtargetで実測確認し、falseならこの経路を高周期処理に接続しない。C++ lock-freeはWCET保証ではない。

## 実ホスト検証
g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/pose_window_feedback_host.cpp
および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer 版を実行。両方PASS、各2187条件（4+3予定slotの各slotを欠落/失敗/成功の3値で全列挙）、全成功組合せ1件だけ許可。各条件で全窓欠落・片側のみ更新・回復・旧窓・重複・範囲外を追加検査。実2 writer thread + main readerで10001窓/worker、70007 record、200000 reader query、許可された窓の期待値違反0。最後の完全健全窓をjoin後に確認。stressの許可件数やlatencyは測定していない。PC sizeof合計24B、is_lock_free=true。ホスト試験済みファイルのblob SHA: header 099fb7873c98f9eb47162d0bb8bac2cf22d8b7fb, test 02cce92cb0723df6f572380d73566f5a58d61052。mainからの再取得で一致。TSan未実行。CIにこの通常/sanitizer試験および#202 Nodeモデルを追加（3e6dd83456ae23580bfd1109d342020c020188dd、確認時点でpush run取得なし）。

## 重要な反例: 期限と論理認可を同一視しない
今回のonTimeは暫定の厳格な valid AND finish<=deadline。#195のD=100us理想モデルの平均4% commit棄却は、処理時間超過とは限らない。固定位相の20%棄却条件では100枠のうち20枠が正しく棄却され、全成功ゲートは永久に回復しない。独立4%棄却を別の仮定として計算すると100連続成功は0.96^100=0.0168703、5健全窓連続は0.96^500=1.36652e-9。実機確率ではなく、独立仮定も#195の固定位相とは異なる。したがって#202の5健全窓復帰へこの厳格bitをそのまま接続するのは不適切。次は実行deadline/skipと論理reject率・姿勢鮮度を別に符号化し、任意処理admissionと推定品質低下通知を分離する。正当な棄却を無視して安全な物理出力と主張することも不可。

## 資源・未検証・次
400+1000=1400局所record/s、最大20 atomic store/s、10Hzに1回の判断なら最大20 atomic load/s。各局所record/atomicを50〜200cyclesと仮定した合計72000〜288000 cycles/s、2x240MHzで0.015〜0.060%（理論、実測でない）。永続RAM PC24B、target ABI未確認、追加画像0B、heap不要、O(1)、窓数に比例しない。実際のchunk毎判断はload数増加。ESP32コンパイル/逆アセンブル・atomic実行時間・RTOS/実機・カメラ競合・推定精度未検証。今回は独立host候補のみで診断worker/既存mode0〜4/本番/基本方針を変更しない。次: timing/availability分離と固定位相反例の回帰、target lock-free検査、既存比較を残すtelemetry-only環境、最低視覚観測頻度/lease境界。
