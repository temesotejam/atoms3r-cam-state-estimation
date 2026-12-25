# 108: 撮影通知の固定容量C++保留と取得時タグ検査
2026-12-25 JST。開始main a2f413152a7d620c61a1b4a7caff4648764f6863。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、096/106/107、dispatch、owner transaction、locked pool、gyro history、lifecycle、CIを確認。107の変更は研究/JSのみのため当該HEADのpush workflowなし。

## 問いと原典
撮影通知を最新値1件とowner保留1件で扱い、未来の通知で古い適格通知を上書きせず、誤epoch/calを棄却できるか。ESP-IDF v4.4 ESP32-S3 FreeRTOS https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/freertos.html : xQueueCreateStatic / xQueueOverwrite (長さ1、task context、値コピー) / xQueueReceive。M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM 。2026-12-25閲覧、上流SHA未固定、外部コードコピーなし。

## 実装と契約
既存CloneCaptureNoticeの型を移動（フィールド変更なし）。tagの一貫した前後snapshotを呼出側から渡し、epoch/cal/sinceUs変更やactivation境界より古いdriver時刻を棄却するhelper。タグの実ロック・カメラ設定切替・ドライバflushは未接続であり、実際の露光境界は別途校正する。ABA禁止。snapshotは同一ロックで取得する。カメラの設定変更と露光は外部で排他する必要がある。
専用の長さ1静的FreeRTOS queueはproducer最新値で上書きし、request/ACK queueには流用しない。ownerの保留は上書きしない。wallと連続gyro時刻を先に固定しhorizon=min(max(wall-lag,0),gyro)を得る。inspectは最大1receive、保留があればreceiveしない。epoch/cal/時刻不正、期限超過、past、適格時のbusyを棄却。future/readyは保持。readyでは実dispatchを先に行い成功/terminal errorでclear、wait_historyでは保持してadvanceLimitで撮影時刻を越えない。次tickで期限棄却すれば進行可能。clock_fault時はadvance禁止。実owner loop、tag lock、タスク通知、RTOS実行は未接続。共通時計が正常であることが前提で、異常な未来時刻の長期滞留やキュー溢れ、reset直後の再初期化を診断する必要がある。画像leaseを保持しないのでexact readの成否は別。

## ホスト検証
実g++ 14.2 C++11 -O2 -Wall -Wextra -Werror、およびASan/UBSan (-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie) PASS。61年齢×31lag×6条件=11346件（2^54超整数時刻）、保留中の追加通知、1回receive、期限/境界、タグ変化/旧driver時刻を検査。初回試験では時刻異常ケースの期待値誤りを修正し、future受信判定より先に既に期限超過/pastの通知を棄却する順序に改善。FakeQueueの逐次合成試験でありSMP/実機/姿勢精度は未検証。
試験したheader blob adc64490692dd2cd2b303db8ccc4f04784f983df、test blob 5f696b62018a3b66c208554cbfa9e5233780fb21。ホストsizeof notice=40B, pending=40B。ローカルgit DNS失敗、連携経由で保存。CI host regression追加、RTOS queue wrapperのターゲットbuild/実行は未確認。

## 資源（設計・仮定）
主要値領域80B（queue40+pending40）、追加画像0B、動的確保なし、追加浮動小数演算なし。tag snapshot各24B（呼出側一時領域）、queue control/handle/stack別。30Hzで40B×2転送=2400B/s、別途保留コピーがあれば3600B/s。200Hz owner tickで仮に1000cycle/tickなら全体0.0417%、30Hz producerで1000cycle/frameなら0.00625%、合計0.0479%（240MHz×2、仮定、OS/画像/融合別）。空pollも負荷になるため通知駆動を次に検証。既存firmware設定・基本方針変更なし。

## 次
実owner loopとgyroの連続coverage/horizon、tag snapshotのロックとreset/cal有効時刻、静的queue target smoke、通知駆動とlost-wakeup対策、現在時刻への高周期姿勢予測、長時間雑音付き3D NEES/NIS。
