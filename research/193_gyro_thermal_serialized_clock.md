# 193: 2スレッドの同一直列化領域と時計取得位置の回帰

2026-12-29 JST。開始main 8447b1b210660f84c0f02c69b7c9fa182fa018dd。README.md、AGENTS.md、docs/PROJECT_POLICY.md、docs/TINY_NN.md、研究索引末尾、#192、transaction/retained slot/policy/実snapshot/CI/platformio.iniを確認。基準実装・基本方針は変更しない。

## 前回CIの確定
#192の run 52440176921 は25/25 jobs success（firmware/camera各envと専用実型C++試験を含む）。#192の記録済み972条件・99採用、sizeof mailbox 136Bはホスト結果であってESPでの新API実行ではない。

## 問いと実装
#190–192のAPIは外部直列化を前提とする。ロック取得前に読んだ時計をcommit/consumeへ渡すと、正しいowner/policy/ticketでも待ち時間を見落とす。時計は共有状態と同じロックを取得した後に読み、prepareは取得した不変コピーからロック外で実施する。

tests/clone_pose_use_serialized_host.cpp を追加。実ThermalPoseSnapshot、実Slot、実Tx、実counter/policyを用い、producer（main thread）とconsumer（std::thread）が単一std::mutexと条件変数で事象順序を固定。条件変数はホスト試験専用でESPのcritical sectionには持ち込まない。3時刻原点（UINT64_MAX近傍を含む）×2段階（prepare→commit、commit→consume）×6事象（なし、正常advance、gap、policy更新、owner変更、retained置換）×5遅延（0/40/59/60/61us）×3効果reserve（0/1/20us）=540条件。期限60us。旧時計を使う対照は実出力なし。失敗時出力不変も検査する。

独立JS組合せ計算の期待値: fresh採用108/540、cached採用180/540、cached誤採用72/540（正しい許可集合に対する差）。fresh誤採用0は試験の期待値であり実行結果ではない。新CIに通常g++ C++11 -pthread とASan+UBSanを登録。ローカルgit ls-remoteはDNS失敗。テスト追加 f66ee5f785b628b46bd95de56a0f57e923a2de01、CI追加 5baf64961e3d207c1fed5943f2d94cbc639c8114。新run 52446974079 は確認時queued。

## ESP32-S3への接続と資源試算
ESP-IDF v4.4.7のSMP資料ではコア単独の割込禁止はコア間排他にならず、共有spinlockを使用する。短いcritical sectionとし、FreeRTOS API・blocking/yieldを内部で呼ばない。生の姿勢計算、センサI/O、ログ、ドライバ出力は外に置く。現行publishはnumeric検査も含むため実ownerへの接続時は保持時間を別に測る。全更新経路が同一lockに従うことが必要。別ロックへの分割、ISRからの呼出、物理効果までの取消は今回扱わない。

仮定: 1kHzのcapture/commit/consume各1回、400Hz producer更新1回、各保持時間Lが等しい。合計3400 lock/s。L=0.5/2/5usなら、保持中の合計core時間は1.7/6.8/17ms/s（1コア相当0.17/0.68/1.7%、2コア合計0.085/0.34/0.85%）。spin待ち、scheduler、時計取得、その他処理は別途。これは占有時間のモデルで測定値・WCETではない。追加画像0B、認可payload増分0B（既存136B mailbox維持）、実target lock/stackの追加量は未測定。角速度10rad/sで61usの遅延は0.0350degの回転量（一定角速度仮定）だが、期限違反の判定とは別。

## 一次資料
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-guides/freertos-smp.html （Critical Sections / Restrictions、実SDKとの一致はCI package情報で別途確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/8447b1b210660f84c0f02c69b7c9fa182fa018dd/include/clone_pose_use_transaction.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52440176921
- https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52446974079

次回: 新CIログの540条件確定、ESP専用短区間adapter/独立smoke、実測lock wait/hold分布とカメラ併用の期限達成率。今回の2スレッド回帰は事象順序を固定した候補試験で、ランダム競合、実RTOS task、実機計測、物理出力同期は未検証。

## 追記: 新規ホストCI実行結果
run 52446974079 / job 162243472883 の実ログ・checkout SHA 5baf64961e3d207c1fed5943f2d94cbc639c8114を確認。g++ 13.3.0、通常とASan+UBSan双方で `serialized cases=540 accepted=108 staleAccepted=180 staleWrong=72 mutexBytes=40`、既存mailbox 972条件もPASS。期待値と一致。40BはUbuntuホストstd::mutexのsizeofでESP spinlockの容量ではない。確認時点ではhostおよび専用job成功、他23 jobs実行中。条件変数で順序を固定するため無作為競合やThreadSanitizerの検証ではない。
