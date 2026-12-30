# 215 Xtensa停止管理の実codegen確認と計測優先度
2026-12-30 JST / 開始main 9800fabf5797bb0013cd55d59d22b6b980510c4b

## 問いと確認
#214のtarget CIで通常周期のCASが除去されたか、そしてCPU余力の増加が命令列から確定できるか。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#202/#207/#214、実旧新header、probe sourceを確認。旧header blob df20937a1a96f22325f83be95c5df7ddbaa7671e、新 deda5f0b04dbc7f98072e07e90fc36349428f220、probe 1747b874e8584d613bbb2e59f2e3329f9f408524。

CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52653079410 の取得30 jobs全completed/success（first page、全件数は未断定）。対象ログ https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/52653079410/job/162942818331 、checkout 3450e8a4e5f956bf34d27f483fd016014af88f45。Platform espressif32 6.7.0、Arduino 3.20016.0、Xtensa GCC 8.4.0+2021r2-patch5。-Os/-O2の独立objectのnmとobjdumpを確認。既存probe firmwareのビルド成功も確認したが、新旧型の実行を意味しない。

## CI実出力（静的命令列、実機時間ではない）
24 wrapper × 2最適化。nmの16進sizeをbyteへ変換。両周期のbegin/completeに対応するs32c1iは旧各1命令位置、新0。旧completeのCASは再試行branchを持つ。新stopもs32c1iなし、通常storeとmemw。-Osのcomplete/retireは旧新ともcallを含むため、wrapperだけで全体サイズや実行回数は評価できない。

|opt|ticks|旧begin/complete B|新begin/complete B|旧begin/complete memw位置数|新begin/complete memw位置数|
|---|---:|---:|---:|---:|---:|
|Os|40|48/72|57/47|1/4|5/2|
|Os|100|48/72|57/47|1/4|5/2|
|O2|40|48/433|60/409|1/15|5/12|
|O2|100|48/465|60/433|1/15|5/12|

sizeof wrapperは旧56B、新64B（40/100tick両方、targetコンパイル時定数でruntime測定ではない）。2 worker +16B、画像0B。通常周期のCAS命令位置除去は確認したがmemwが残り、beginでは増加。-O2 100tickの通常成功beginを分岐先まで手で追うと旧17命令（CAS1、memw1）、新21命令（CAS0、memw5）。旧CASは0x17、新barrierは0x1b/1e/23/30/37。新旧とも停止直後の物理実行開始や停止時間を保証しない。

## 理論感度と優先度
単純加算仮定として通常成功beginの差を d_begin=C_CAS-4*C_MEMW-1 cycles と置く（その他1cycle/命令、wsrもその近似、pipeline/cache/競合は省略）。MEMW 1/5/10/20/50 cyclesの損益分岐CASコストは5/21/41/81/201 cycles。CAS 10/25/50/100/200との25組の算術列挙で新有利14、不利11、同値0。これは仮定の感度であり確率・実機cycle・全周期の比較ではない。completeは窓境界/欠落/再試行により経路が違うので静的memw総数から時間を換算しない。SCを弱めることは行わない。

2core 240MHz、400+1000Hzでbegin+completeの平均削減 d cycles/slot とすれば 100*1400*d/480e6 %ポイント。10/100/343/1000 cyclesで0.00292/0.02917/0.10004/0.29167ポイント。画像CPU時間1ms/frame削減なら10Hzで0.5、30Hzで1.5ポイント（CPU時間を仮定、DMA待ちを含む壁時計とは別）。0.1ポイントという#214比較基準には平均343 cycles/slot必要。新方式の実時間上の優位はまだ決定不能。micro最適化をさらに続けるより、#207同条件telemetry比較と#202の任意画像chunk/必須視覚観測分離へ進むことを暫定優先とする。

## 実機計測手順案（未実施）
ESP-IDF v4.4 speed guide https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-guides/performance/speed.html は hal/cpu_hal.h の cpu_hal_get_cycle_count() と固定core、flash cacheによる微小benchmark変動を記載。固定環境のAPIコンパイル可否は未確認。GCCのtarget/memory-order説明 https://gcc.gnu.org/onlinedocs/gcc/_005f_005fatomic-Builtins.html 、内部DRAM配置 https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/memory-types.html 。外部コード転用なし。

1. 旧/新を同じcore、240MHz固定、内部DRAM、同一最適化設定で比較。各50窓（5秒）を繰返し、順序AB/BA交替、同じslot/classification列。無計測baselineと空測定も用意し、測定器の費用を別記。cycle差はuint32_tの差で1回の測定をwrap周期未満にする。
2. begin/completeを通常、窓末、欠落後、stop競合、ACKに層別。短いcycle計測と共通us時計の予約→完了・stop→ACK elapsedを別々に取得。割込やpreemptionを含むcycle差を純粋CPU占有と呼ばない。p50/p95/p99/maxと欠落・退役合計の一致を記録。稀なstopは各runの末尾に1回、別のrun群で測る。
3. cameraなし/共有scan同core/別coreを比較、同じカメラ条件・画像処理量を固定。ログは計測後に出す。差が平均343 cycles未満でもtail/停止契約に有益なら別理由で採用可能。単独の命令数で採用しない。
4. #207 telemetry-only on/offと400Hz/1kHzのdeadline計測を優先。#202の100ms窓の任意chunk抑制と、推定に必要な観測を別管理する。最低観測頻度は未確定であり、保証できない場合は明示的に劣化を通知。

## 未検証
実機未接続。今回実施はCIログ読取/静的命令列解析/25条件算術のみ。実機CPU負荷、RTOS競合、link済み新旧型の命令列、長時間運用、姿勢精度、視覚観測機会は未検証。本番firmware、基本方針、既存baselineは不変。
