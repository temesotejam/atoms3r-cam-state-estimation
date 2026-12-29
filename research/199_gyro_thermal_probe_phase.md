# 199 capture→commit実時計と発行重複の層別計測
2026-12-29 JST / parent 47c4462120afc082dbb620fa5265c23561d9295b

## 問い
#198の2core診断で、commit棄却を平均応答時間だけでなく実capture時のsample age・実commit時計間隔・途中の新しいpublish有無で分けられるか。README/AGENTS/PROJECT_POLICY/TINY_NN、全索引、#195/#198、実transaction/serialized adapter/診断・camera診断・CIを確認。#198 CI run 52489616322 全27 jobs成功（pose-use-cross-core job 162384175449含む）。実機ではない。
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52489616322

## 設計
本番APIは変更せず診断だけでClockを置換。producerの成功publish時にsample時刻とserialを同じ既存mux内で更新し、consumerの既存capture/commit/consume用esp_timer_get_timeとともに記録する。capture成功後とcommit試行後のstampを退避し、認可処理終了後に単一writerで集計。失敗captureはage対象外、prepare失敗はcommit間隔対象外。commit成功後のconsume失敗はcommit棄却に混ぜない。ageはsample時刻からcapture内部時計までであり、露光時刻でもタイマー起床位相でもない。age 0..499,500..999,1000..1499,1500..1999,2000..2499,2500以上の6帯にattempt/advanced/rejectedを記録。serialの変化は新しい成功publishとの重複であり、棄却の唯一の原因とはみなさない。exact retained ticketの置換があればcommit成功しない契約からadvancedAccepted=0を検査する。captureからcommitまでの2時計差は間のpreemption、準備、lock待ちを含む。既存時刻取得を利用し新たなlockや画像bufferなし。両workerの終了後にのみ出力。timer開始呼び出しの前後も初期化時のみ記録して共通firstUsと比較可能にするが、実callback dispatch時刻・正確な内部開始位相を意味しない。

## 合成と資源
V8独立整数モデル: age 0..2999us、間隔0/50/100/500/1000us、age<2500の次のpublishは2500、age>=2500は1回欠落した仮定で5000。等時刻publish先行。15000試行、重複1650。6帯各2500、重複は 0/0/0/500/1150/0。実機棄却率ではない。C++ host回帰候補を同モデルと異常stamp・独立reject/異常acceptで追加、CI通常/ASan+UBSanに登録（この時点未実行）。2 histogram 128B、3x6 uint32 72B、2 counter 8B=208B。stamp 24B、publish metadata 16B、各workerのtimer開始境界16B x2、従来空clock置換差はABI padding別、静的増加の構成要素合計280B（厳密な差はlinkで確認）、画像0B。5秒最大5000 capture+5000 commit集計、最大3000 clock呼出/秒で各metadata copy。追加集計を1回100..300cycles、metadata copyを1回20..60cyclesと仮定すると (2000*100+3000*20)/(480e6)=0.054%、上端0.163% dual合計。計測・キャッシュ実時間ではない。commit計測はconsume前にstamp退避のみ、hist workは後、ただし記録を含む応答時間は以前の非計測版とは同一でない。5秒の固定回数でuint32飽和は発生しない。合成静止のため角度精度は不変との保証はない。
一次資料: https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html (task dispatch、遅延/coalesce、us時計)
https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual-core)

## 次
新CI・RAM差の確認、camera取得のみ/共有Y8走査を同一の独立診断に導入し、撮像負荷・初期位相・処理期限を比較。実機・実CPU・TSan・カメラ併用・物理効果・姿勢精度未検証。基本方針・本番ファーム変更なし。
