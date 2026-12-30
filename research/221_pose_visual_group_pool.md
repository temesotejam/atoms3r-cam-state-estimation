# 221 実LockedCameraPoolと共通視覚結果の並行回帰
2026-12-30 JST / 開始main 7bf6e9f77f464db41c62cb65a6ef096d248b7f36

## 問い・一次資料
#220の共通結果管理を実際の共有画像プールに接続すると、2 readerが別々の画像を保持している最悪slot条件でもproducerを止めず、停止や異frameを誤採用しないか。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#220と既存ヘッダ・CIをmainで確認。#220最終commitのpush workflow照会は空（CI成否不明）。
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7bf6e9f77f464db41c62cb65a6ef096d248b7f36/include/pose_visual_group.hpp (blob 3ed4e5b37a232ec592efe2b7a558fc17305e4462)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/7bf6e9f77f464db41c62cb65a6ef096d248b7f36/include/locked_camera_pool.hpp (blob fd29a90f126a034c47697c575bca17557401b1cb)
- 同commit include/shared_camera_pool.hpp (blob eea9fdc6f21dd81b906eead61a07e3bdbc0a5da1)
- https://docs.m5stack.com/en/core/AtomS3R-CAM : 公称240MHz x2、GC0308最大30fps。
- https://github.com/espressif/esp32-camera/blob/master/driver/include/esp_camera.h : driver framebufferの返却契約。
- https://github.com/espressif/esp32-camera/blob/master/README.md : PSRAM書込/YUV/RGB/Wi-Fiの負荷注意。上流master参照、固定SDKとの差分・実機帯域は未確認。外部コード転用なし。

## 実装・PC検証
tests/pose_visual_group_pool_host.cpp のみの接続候補（本番ヘッダ不変）。begin→readExact→callback内期限・鮮度preflight→RAII release→finish。exact missにlatestを代入しない。workerは非throw、pointerを持ち出さず、副作用なし、固定寿命、同一clock domainを前提。stop/invalidate後も実行中callbackは正常終了させ、finishで棄却する。開始後の即時中断・callback開始前のstop再検査は実装していない。
PC g++ Debian 14.2.0-19 x86-64、-std=c++11 -O2 -Wall -Wextra -Werror -pthread と -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -pthread の両実行でPASS。直接cloneはDNS失敗、API取得の3ヘッダを復元しgit hash-objectで全blob一致。試験blob 2682660e096d7e99348784f49e4584f5e2761700、commit dcd03fa96af633877f6aa7b3e49ef37265c2bc70。
- 3 mode（正常/stop/invalidate）×2（同/異frame）×40=240 fixture、各2 reader実thread＋producer実thread、両lease保持中に32回publish、初期2枚込み8160 publish成功（並行中7680）、drop/内容変化なし。
- 40同frame正常pair採用、40異frame正常pair拒否、160 stop/invalidate fixtureの両結果棄却。停止中の早期retiredなし、join後pool drained、重複消費拒否。
- 別の逐次fixtureでexact miss時callback未実行・退役可を確認。また新しい同一frameで両channel処理失敗した場合、旧未消費pairは鮮度内なら依然採用されることを確認。#220の仕様どおりだが、新規窓の成功と混同してはならない。片側成功/片側失敗と窓IDの統合は次回。
- 同期はbarrierで意図的に保持期間を作った順序。自由競合、TSan、実時計経過、実画像の追跡精度、実RTOS/targetは未検証。payloadは16Bまたは4Bの合成値であり、転送時間は測定していない。

## 資源・判断
4slotは最新1＋別々の2reader保持を除いても書込先1を残す（単一writer、2client、serial枯渇なしの前提）。160x120 Y8 x4=76800B=75KiBの既存payload、追加画像バッファ0B。管理group PC sizeof248B不変。固定slot/clientで定数時間（一般化すればpool reserve O(S*C)、exact search O(S)）。2 channelのbegin/finish 4 lock対、pool acquire/release 4対、snapshot/consume 2対=10対/pair、10Hzで100対/s。1対100〜500cycles仮定、2x240MHz全体で0.00208〜0.01042%の部分試算（producer、clock、待ち、画像処理、OS除外）。target実測ではない。2 readerの同時保持を許容しても画像寿命は長期保証しない。任意処理を必須補正のpair待ちに入れない。

## 次
窓ID/要求frameに束縛する消費（旧pairを新窓の成功として数えない）、片側失敗・再取得と期限の境界、#216予約/#217carry/#207 telemetry接続。CI登録・target/実機負荷・姿勢精度は未検証。基本方針と本番ファームウェアは変更なし。
