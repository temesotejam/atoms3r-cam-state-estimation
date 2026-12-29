# 209 固定容量C++の明示closeと欠落累積
2026-12-30 JST / 開始main 89122022b5eed3371b558079a63e0aea55a3ab64

## 問いと設計
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#207/#208、実split/telemetry header、CIを確認。#208のモデルを実splitのdecode契約に互換な独立C++11候補へ移した。既存split/telemetry/firmwareを変更しない。単一writerのadvance(target)は、以前のslotが完了または放棄済みの場合のみ呼ぶ。末尾slotのauto-closeは維持し、次窓recordでも旧窓を確定する。複数窓jumpでは旧窓の欠落・lateを累積、最新の空窓だけ公開。旧slot再記録・逆行・範囲外を拒否。累積closed/missing/late/publicationsはowner専用、または外部同期による退役後のみ参照可。readerは既存decodeで期待窓IDを検査。relaxed atomicは複数wordの同時観測や最新値を保証しない。同じ窓IDは一度しか公開しない有限run。外部ACKと時計鮮度ゲートは未実装。
一次資料: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （遅延callback・周期集約）、https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html （relaxed/target依存）。外部コード転用なし。

## ホスト検証
Linux x86_64 g++ C++11 -O2 -Wall -Wextra -Werror -pthread、別途 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie。依存header blob 1c3732fd35f97109c8f5b218948f2f99651691aa と一致。4枠×6状態の全1296組×5 gap=6480条件を旧実splitとの比較と独立カウントで検証。旧未公開1080条件、明示close後は全6480条件でtiming/qualityを検査成功。49窓jumpで4898欠落・late1・公開1回、2047窓上限までのjumpで204698欠落。旧slot・逆行・上限超過拒否。2thread自由走行200000 query（timing一致43/68件、通常/ASan+UBSan、スケジュール依存）、別途release/acquire handshakeで2047窓すべてcross-thread readを確認。両実行PASS。handshakeは実機負荷・タイミングのモデルではない。TSan/target実行なし。
検証blob: header 8d3bd3cb7b2a24bd0ebe939735b1188dd61abf7e、test bc9cd218ed7bf626a0d7b7af51eb1fdbd391bb2f。CIに#208 JSと今回C++通常/sanitizerを登録、新run未確認。

## 資源と制約
PC sizeof 48B vs old32B、追加16B/worker、2 worker 32B増（target ABI未確認）、PC lock-free=true。追加画像・mutex・timer・動的確保なし。advanceはgap非依存O(1)、公開1回につき2 atomic store、通常最大40 store/s/2worker（同一記録呼出でgap closeとauto-closeが連続する場合は4 store）。100〜400 cycles/close仮定、20 close/s /480MHz = 0.00042〜0.00167% dual CPU追加試算（record/read/cache/OS除外、測定なし）。有限上限2047×100ms=204.7s、最大slot数127×2047=259969で32bit累積は範囲内。全窓履歴・累積品質分類は保持しない。最新値鮮度・物理精度・実機CPUは保証しない。

## 次
単一writerのin-flight完了/退役ACKとreader時計の組合せを設計・回帰し、誤closeやstale healthy採用を防ぐ。既存#207診断への接続は別段階。長時間epoch、最低視覚観測頻度、lease、実機オン/オフ比較を継続。基本方針・本番firmware不変、実機未接続。
