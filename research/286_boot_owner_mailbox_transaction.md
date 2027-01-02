# 286 BootReplayOwner と mailbox の一回性・commit境界
2027-01-02 JST / V8合成契約モデル / 採用保留

## 問い
main b34e8965cbe930ca0fc56cd06e41b300027d44a9 の README.md, AGENTS.md, docs/PROJECT_POLICY.md, docs/TINY_NN.md、研究索引・#283/#285、boot_replay_owner.hpp、boot_timed_mailbox.hpp、boot_deadline.hpp、mailbox host test を確認。現在の owner.publish は matching pending を消費し、期限検査後 live/provenance に代入する。mailbox.publishTimed は別の lock 取得後に期限・epoch・sampleUs を再判定する。単純に順に呼ぶと後者の拒否で内部 live だけ更新される。一方 mailbox の時刻だけでは同一 sampleUs での通常推定更新後の古い候補、取消・gap、旧 permit を識別できない。

## 候補契約
- 単一 owner で prepare（重い replay は lock 外）し、候補に epoch/key と owner revision（入力イベント・通常更新・invalid 等の境界）を結合する。新しい入力が来た場合は古い候補を破棄し、新しい許可を必要とする保守的な案。revision overflow は wrap せず reset/new epoch に移行すること（モデル未試験）。
- lock 取得後に key/revision/epoch、状態時刻 watermark、未来時刻、期限・tail を検査。matching attempt は成功・失敗とも一回消費、旧 key は新しい許可を消費しない。正常時だけ live/provenance と mailbox 値を固定サイズで代入し、読者に公開。reject で通常状態や公開値は変更しない。
- owner の live を外部から参照させず、通常 feed/reset/invalidate/cancel/gap も owner に直列化する。読者は mailbox のコピーのみ。これが守られるなら mailbox commit 成功直後に owner private state を lock 外で非失敗代入し、次の owner 処理を開始する前に完了させる代替も比較対象（今回のモデルは同一論理 commit として扱う）。ISR から直接変更しない。再入 callback 禁止。物理的に別タスクが reset できる設計では別途線形化が必要。

## 実行結果
`node tests/boot_owner_mailbox_transaction_model.js` で再現可能。今回 V8 JS 関数を実行した結果:
```json
{
  "cases": 10080,
  "eligible": 218,
  "guardedMismatch": 0,
  "guardedRejectedMutated": 0,
  "liveFirstMismatch": 902,
  "mailboxFirstWrongAccept": 1444,
  "equalTimeStaleAccepted": 82,
  "retryAccepted": 0
}
``
9種の prepare 後変化（なし、同時刻通常更新、新時刻通常更新、無効化、取消、gap、reset、新permit、入力のみ）×4時刻×7 lock 待ち/時計逆行×4 tail×5残期限×2初期有効性。比較 A は owner key/revision が正常なときに live を先行代入した仮想接続、比較 B は mailbox 単独の eligibility のみで公開する仮想接続。これらは実コードの実測発生件数ではない。guarded は独立の event trace oracle と比較し、reject 時の live/pub/mark/revision 保持、旧keyで新permit非消費、一回性を検査。grant の期限が最短となる範囲に限定し、3s/ready+20ms は #285 に委ねる。実スレッド・実 C++・物理姿勢・UINT64 境界・長時間 revision wrap は未検証。

## 資源とトレードオフ
追加 revision は uint64_t 8B、prepare に revision 8B と既存 key/epoch を保持、合計追加フィールド16B（alignment、実ABI除外）。PC #283 の AsyncTilt 104B、#285 試験 payload 48B を使う仮定では commit コピー152B、ESP32-S3 32bit word 換算38語（実命令数ではない）。追加画像0B。検査O(1)、replay O(k) は lock 外。仮に追加コピー/検査が250/1000 cycles、再初期化10Hz、240MHzなら追加片core 0.00104/0.00417%、2core合計 0.000521/0.00208%。割込/PSRAM/lock待ち/clockを含まない理論値。replay中に新入力を処理できる構成では revision 破棄が増えるため、1kHz 時の成功率を次回評価。誤った姿勢の公開を避ける契約であり真値精度の改善は未評価。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b34e8965cbe930ca0fc56cd06e41b300027d44a9/include/boot_replay_owner.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b34e8965cbe930ca0fc56cd06e41b300027d44a9/include/boot_timed_mailbox.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/b34e8965cbe930ca0fc56cd06e41b300027d44a9/include/boot_deadline.hpp
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （spinlock、短い非blocking critical section）
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core）

## 次
実 owner の prepare/commit 分離・private candidate と mailbox の接続、同時刻通常更新・未来時刻の通常publish・reset/cancel/gap・revision overflow の C++ 回帰、lock内外コピーの target WCET と高周期時の再初期化成功率。FIFO欠測、3D視覚慣性融合・共有画像も継続。CI/ESP32ビルド/実機未検証。基本方針・本番ファームは変更なし。
