# 218 解放後の視覚結果commitと停止・世代同期 C++11
2026-12-30 JST / 開始main 4a20000b74f69bcf359c6c4de87cff04e5fc0b5d

## 問い・原典
README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、#217、実locked_camera_pool.hpp/shared_camera_pool.hpp/pose_camera_load.hppを確認。#216 push run照会は空でCI成否不明。#217のrelease境界とstop/ticket競合を小さな独立C++候補として検証。
- https://docs.m5stack.com/ja/core/AtomS3R-CAM : 2×240MHz、GC0308最大30fps、公称8MB PSRAM。
- https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/system/esp_timer.html : 起動基準64bit us時計、deep sleep原点再設定。
- https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/system/freertos_idf.html : SMP spinlockと短いcritical section。対象固定SDKのclock呼出し命令列・critical内の実時間は未検証。
- 実poolは開始mainのinclude/locked_camera_pool.hpp (blob fd29a90f126a034c47697c575bca17557401b1cb) とshared_camera_pool.hpp (eea9fdc6f21dd81b906eead61a07e3bdbc0a5da1)。直接cloneはDNS失敗、API取得テキストをPC作業領域に復元しgit hash-object一致を確認してcompile。外部コード取り込みなし。

## 設計
include/pose_visual_commit.hpp は1非再入owner/独立結果channelの固定容量候補。beginで世代ticketとbusy、pool callback内で開始予算・鮮度・重複・stop/世代を検査、画像演算はlock外で副作用なしの値だけ算出。read/readExactが戻りRAII解放後、同一gate lockでclockを読み、stop/世代/期限/鮮度を再検査して小さい値だけcommit。stop/invalidateとsnapshotも同一lockで直列化。exact missは代替画像を使わない。stopは新規run拒否・公開済み値無効化、busy解除は解放後。retiredは当該gateのlease/commit完了であってtask joinや全pool drainではない。snapshotは呼出し時鮮度を検査しコピーを返すが、返却後の消費側の認可までは保証しない。時計単調性、driver_usの共通時計domain、非例外callback、非blocking clock、全callerの寿命管理、一定の鮮度閾値をcaller契約とする。生driver_usを無検証で使うことは禁止。1gate内で同一seqの複数chunk公開は不可。複数の独立結果channelは別gateを使用する案、共通stop世代と全chunk一括commitは次回。期限は排他的(now<deadline)、ageも排他的。sampleからunlockまでの実時間の上限は未保証。値はuint32_tの診断用で姿勢融合ではない。

## ホスト実行結果
g++ 14.2.0 Debian x86-64、C++11、-O2 -Wall -Wextra -Werror、-O1 -g ASan+UBSan（CIと同じ-no-pieも再実行）すべてPASS。テスト・headerのmain blobとPC実行ソース一致。
- tests/pose_visual_commit_host.cpp：release遅延を注入する代替pool、16 work ×16 release ×3 revocation ×2 age=1536条件。期待値を独立列挙するとaccepted425、revoked1024、late42、stale45。late42は全件演算終了時点では期限内（解放時間が原因）。実2thread停止先行200試行で早期retired/停止後commitなし。exact miss、重複、snapshot鮮度、予算境界もassert。自由競合・TSan未実施。
- tests/pose_visual_commit_pool_host.cpp：実LockedCameraPool<4,2,std::mutex> 100 fixture、publish1700。lease中に同一thread producerを模擬して8回publishしてもpayload維持、別channelでexact成功、上書き後exact失敗、stop中retired拒否・解放後drained/retiredをassert。実poolでの別thread producer競合は未試験。4byte合成payloadであり実画像精度・帯域とは無関係。
- .github/workflows/firmware-ci.ymlに両試験を登録。新CI成否未確認。

## 資源
PC sizeof gate=96B (std::mutex込み)、Result=40B。2gateならPC192B、追加画像payload 0B、候補Resultはstack上。target ABI/stack実測ではない。通常runはgateのlock/unlock対3回と時計3回、既存pool lease lockは別。必須10Hz+独立任意40Hzの50run/sを仮定すると150対/s。1対100〜500cycle仮定、2×240MHz合計で0.003125〜0.015625%（時計・待ち・比較・snapshot・実演算を除く部分試算）。単一runの制御O(1)、pool exact探索は固定S=4。deadline/revocationで不正採用を防ぐが、観測頻度・姿勢精度改善は未測定。

## 次・未検証
#216必須予約と#217のcarry/欠落集計への接続、複数chunkの共通世代・全channel停止ACK、結果消費側の世代再検査、実pool並行producerとrelease時刻注入、clock domain校正、#207同条件telemetry比較、長時間epoch、target codegen/RTOS/実機評価。今回は単独候補に限定、既存baseline・本番firmware・基本方針を変更しない。
