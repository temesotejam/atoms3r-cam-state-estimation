# 191: mailbox消費時の寿命・設定再照合と物理効果期限の余裕

2026-12-29 JST。開始main 3269db61ddffb1f8e5b5e68ff20f7335040988a3。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、#190実装・実型テスト・slot・policy・依存一覧を確認。#190のpush CI run 52423234801 は24 jobs success。ただし既存host workflowにclone_pose_use_transaction_host.cppの実行なし。

## 問いと新知見
#190のPoseUseCommitはticket、prediction、useUs、deadlineUs、boundAtDeadlineを持つが、ownerとpolicy revisionを保持しない。別ownerの同一ticketや同じbudget値への設定再変更を下流で識別できない。commit成功後にqueueで待つ時間と、実際の物理効果までの時間も別。commit失敗時に旧mailboxを残す契約を「新しい認可が成立した」と取り違えない。旧mailboxは独立に全条件を満たせば再利用可能という#190の契約を維持し、exactly-onceは追加要求とする。

## 設計候補（本番実装変更なし）
- mailboxはtrusted owner handle、policy identity（またはprivate policy snapshot）、retained ticket、認可時刻 C、絶対期限 U を不可分に保持。consumerは同じ直列化点で現行owner/policy/retainedを再検査。
- consumerの現在時刻 T と、検査から不可逆な外部効果までの保守的上限 B に対し C<=T<=U && B<=U-T。差分を使い64bit加算overflowを避ける。Bは実測平均ではなくスケジューリング、コピー、通信、driver/device、時刻読み出しを含めた契約上限。上限が不明な場合は物理効果期限を保証しない。
- dispatch後のgap/設定変更はすでに発行された命令を取り消せない。必要ならdriver側cancel/epochチェック/watchdog等の別契約が必要。外部I/O待ちや任意callbackをSMP spinlock内に入れない。deep sleepをまたいで古いmailboxを復活させない。

## 独立モデル
tests/clone_pose_mailbox_effect_model.js のrunをV8で実行。整数時刻、3開始時刻（UINT64_MAX近傍）、4期限幅、7待ち時間（時計逆行含む）、5効果上限、7状態、実効果0または上限。B=0は同値2試行。独立oracleとの一致および各採用の期限をassert。
```json
{
  "cases": 5880,
  "accepted": 648,
  "taglessBad": 432,
  "noReserveBad": 522,
  "withoutClockBad": 234,
  "postDispatchGap": 207,
  "advanceAccepted": 216,
  "failedCommitAccepted": 216
}
```
taglessBadはowner/policy省略、noReserveBadは効果上限省略、withoutClockBadは下限時刻省略の対照。重複あり、故障率ではない。postDispatchGapは正の効果遅延中にgapが発生し得る採用試行数（実発生ではない）。failedCommitAcceptedは旧boxがなお独立の条件を満たす場合。上限違反時は保証外。数値姿勢誤差は#186の上限モデルを前提とし、今回は新たに検証しない。

## 資源と精度
owner 8B、revision 8Bを直接表現できる設計なら+16B/box（private policy snapshot 32Bをそのまま同梱なら+40B、整列・実型sizeof未計測）。画像追加0B。追加検査はO(1)、三角関数不要。200cycle/回仮定、1kHzで片core 0.0833%、dual全体0.0417%、240MHz仮定。ロック待ちと外部I/Oは除外。10rad/s・遅延100us/500us/1msの回転量は約0.0573/0.2865/0.573deg（一定角速度のみ、実機測定なし）。U延長は#186の誤差予算と競合する。

## C++検証の進捗
ローカルgit ls-remote はDNS失敗。実ソース取得はconnectorで可能だがホストへの一括転送は未実施。既存CIに独立pose-use-transaction jobを追加し#190実型テスト通常/ASan+UBSanと今回JSを指定。CI結果は別途確認、今回のV8検証はC++実行ではない。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/3269db61ddffb1f8e5b5e68ff20f7335040988a3/include/clone_pose_use_transaction.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/3269db61ddffb1f8e5b5e68ff20f7335040988a3/include/clone_thermal_retained_slot.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52423234801
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html （単調boot内us、deep sleepで再始動）
- https://documentation.espressif.com/projects/esp-idf/en/v5.5.1/esp32s3/api-reference/system/freertos_idf.html （SMP spinlock、短時間排他。SDK固定版との差未照合）

次回: #190専用CI結果・失敗修正、実型mailbox owner/policy metadataと消費ゲート、driverの上限・取り消し契約、実RTOSと実機計測。基本方針変更なし。
