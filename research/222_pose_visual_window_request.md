# 222 観測窓・要求frame束縛と有界再試行
2026-12-30 JST / 開始main dfbf0baa6d9b1d0d30a1e59101eb2840e5f6d0d9

## 問いと一次資料
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#216/#217/#220/#221、実PoseVisualGroup、実pool接続試験とCIを確認。#218/#220/#221最終commitのpush workflow照会は空（成否不明）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/dfbf0baa6d9b1d0d30a1e59101eb2840e5f6d0d9/include/pose_visual_group.hpp (blob 3ed4e5b37a232ec592efe2b7a558fc17305e4462)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/dfbf0baa6d9b1d0d30a1e59101eb2840e5f6d0d9/tests/pose_visual_group_pool_host.cpp
- https://docs.m5stack.com/en/core/AtomS3R-CAM — 240MHz×2、GC0308最大30fps（公称）。
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html — us時計、deep sleep後は原点変更。固定SDKとの差分、実時計・露光時刻は未検証。外部コード転用なし。

#221で、最新要求が失敗しても以前の未使用pairが採用可能と判明した。以前の処理の期限が旧窓終端を越えて設定された場合、旧pairを新窓の成功として計上しうる。一方、すべての処理期限を窓終端以下に束縛すれば、この特定の旧窓反例は期限判定だけでも防げる。明示要求IDは同窓内のframe変更、再試行、telemetryの帰属にも必要。

## モデル契約
単一scheduler/消費owner・2channel、同一時計domain、整数ms。窓ID、要求frame seq、要求serialを発行。各worker ticketに要求identityとattempt serialを保持。両結果が現行要求・同一frame・期限・鮮度・停止条件を満たした場合だけ一度消費する。旧結果を利用できる既存APIは維持し、窓成功とは区別する。
同窓で片側失敗なら成功側の小さな結果を保持し、失敗側のみexact再取得して再試行する。新frameへ変更する場合は両workerの解放/finish完了後に要求を更新し両結果を捨てる。旧ticketは新workerをretireできない。stop/close中も強制解放しない。新窓では前窓要求より新しいframeのみ許可する保守的案（前窓未採用でも同frameを禁止するため低FPS時には有効観測の機会を減らしうる）。これは10Hz新規観測の計上用候補であり、低FPS時の最適な再利用方針ではない。
実装時はgeneration/clock domain、seq+capture stamp、ticket owner、単調な64bit counterと枯渇処理、消費と新要求変更の同一lock線形化を既存#220契約から維持する。モデルでは固定seq→stamp対応とJSオブジェクトidentityで簡略化。retiredはin-flightゼロのみであり、停止完了やtask joinではない。実poolのexact失敗は代替frameを暗黙採用しない。

## V8合成検証
tests/pose_visual_window_request_model.js (commit 82d02ec0845fa30fbbafe80aadd5080d4cda2817, blob f08fa03256b85f3ca7c401200853d43d22ceee55)。V8上で保存したexperiment関数を実行、main再取得の内容一致を確認。前窓frame1 capture80ms、現窓[100,200)ms、frame2 capture110ms、frame3 capture150ms、鮮度150ms。旧期限100/195ms、初回完了130ms、再試行完了160ms、消費170/200ms。成功/品質失敗/exact miss/誤frameを列挙。再試行なし/同frame失敗側のみ/新frame両側、stop有無、旧消費済み有無を組合せた。比較legacyは実#220のseq単調・pair期限条件に基づく簡略モデルであり実C++の実行ではない。新frame強制変更には両側成功後に変更する非最適なストレス条件も含む。
- 24,576条件、独立期待式と重複消費の合計49,152比較PASS。
- legacy採用1,386件中、旧窓/要求不一致998件。厳格候補採用388件、誤帰属0件。厳格採用のうち同frame片側/両側回復132件、新frame回復128件。列挙数であり発生率ではない。旧期限195msの設定は意図的に窓をまたがせた反例で、通常の100ms窓を正しく設定した性能比較ではない。
- 16個の別境界fixtureでin-flight時retarget拒否、旧ticket再finish拒否、stop/close後棄却、期限等号拒否、誤窓consume拒否、drainを検査。
- 厳格側のwork開始47,104回。初回2処理に加え、同frame retryは最大2処理、新frame変更は追加2処理。今回のモデルでは実lease、処理時間のばらつき/overrun、capture誤差、stopとconsumeの自由競合、姿勢補正を再現しない。Node単独実行・C++・実機未確認。

## 資源と採用判断
要求ID uint64、窓ID uint64、要求frame seq uint64、stamp uint64を共通保持し、既存active/resultに要求IDを各1個追加する保守的な増分は32+4×8=64B（理論、alignment/既存再利用次第）。追加画像payload 0B、固定2channelでO(1)。現行10Hz、同frame片側再試行1回なら追加演算1回/窓。仮に画像処理が1回6ms純CPU時間なら10回/sでdual-core全体3ポイント増、両側やり直しなら6ポイント増（実測ではない）。再試行は残り時間・鮮度・解放見積を満たすときだけ、1回上限候補。任意chunkの結果を必須観測の成功条件にしない。管理メタデータより重い画像演算の再実行を抑えることを優先する。実際の精度改善は不明。

## 次
C++11候補を既存groupを残して実装し、実LockedCameraPoolで片側exact miss、要求変更、世代、同一frame再試行、解放後期限・消費の同期を回帰。低FPS時に前窓未消費frameを補正に使う場合も新規観測頻度とは別に計上する案を比較。#216予約/#217carry/#207 telemetry統合、実機CPU・精度計測。基本方針・本番firmwareは変更しない。
