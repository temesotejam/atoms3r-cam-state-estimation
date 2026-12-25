# 120: 安定領域の固定容量publisher guard C++
2026-12-26 JST。開始main ebcea914c00e3ae45219c8fd97915161f7e4bc00。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、119、stop drain、capture tag gate/static queue、event wake、CIを確認。119 CI全24 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51798621244 。実機未接続。

## 問い・実装
共有カメラを止めず、姿勢推定subscriberのendpointを通知完了前に解放しない小さなC++機構は可能か。include/clone_publisher_guard.hpp を追加。単一producer・直列owner・task context、guard自体はcamera serviceの安定領域に置く。attachは初期化済みendpointを登録、closeは新規admission禁止、withPublisherは同一ロック内でopen/activeとpointerを確認し利用権を得る。callbackはロック外、タグ・画像利用・queue・notify・epilogueをすべてその同期callback内で完了する。RAIIでactiveを解放。callbackが例外を送出するホスト経路も検査する。callback本体以外（コピー/デストラクタ、非同期処理、保存pointer）にendpointアクセスを逃がさない。強制task削除は不可。再入admissionは拒否。detachはclosedかつ非activeの場合のみpointerを返す。再登録は旧endpointの他通知元、worker、owner、queue drain、OS task lifetime等を別途確認後に行い、新epochを使用する。guardのquiescenceはpublisherだけであり、これらを保証しない。close中も共有camera本体と他subscriberは独立動作する前提。永続障害時はcloseしたまま隔離し強制freeしない。既存tag gateを置き換えない。

一次資料: ESP-IDF v4.4.2 ESP32-S3 SMP https://docs.espressif.com/projects/esp-idf/en/v4.4.2/esp32s3/api-guides/freertos-smp.html （割込禁止だけでは他coreを排他できない、spinlock）、C++ working draft https://eel.is/c++draft/thread.mutex.requirements （mutex同期規約、参照URL）、M5Stack https://docs.m5stack.com/en/core/AtomS3R-CAM 。公開資料確認と設計上の参照、上流commit未固定、外部コードコピーなし。既存clone_event_wake.hpp blob 4d314f52dafd025633f050aa62d6931c0eb8b9c2 はホスト転記後git hash-object一致。

## 検証
PC g++ Debian 14.2.0-19、C++11 -O2 -Wall -Wextra -Werror -pthread および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -pthread。両方PASS: 1000反復×queue成功/失敗×notify成功/失敗=4000条件、1000実thread handoff、例外経路。closeをqueue callback内に挿入、notify/epilogue中のdetach拒否、通知失敗時の結果分離、再登録、重複admission拒否、thread join前のmutexによるepilogue可視性を検査。queue/notifyは模擬、既存wake adapterは原文。実tag/lease/static queue/RTOSは未接続。TSan未実施。網羅的なC++並行動作や実時間保証ではない。新規CIに同じhost試験を追加。実機・新CI未確認。

## 資源・精度
PC sizeof gate=56B（std::mutex 40B、pointer 8B、bool 2個、padding）。32bit targetのpointer 4B + bool 2個 + Lockとpaddingの設計、target sizeof/lock実行時間は未測定。追加画像0B、FP演算0、動的確保をguardは要求しない。30fpsで正常時begin/end 60 lock区間/s、各1000cycle仮定で240MHz×2全体0.0125%、片core0.025%。close/poll、競合、IRQ、queue、通知、driverは含めない。閉鎖中もproducerが毎frame admissionを検査するなら30区間/s。精度、停止遅延、他app FPSは未測定。

## 次
ESP32-S3 lock adapterと実tag/queue/notifyを同一callbackに接続するtarget smoke、停止中visual棄却、永続障害隔離、実owner/worker loop・期限優先、遅延姿勢高周期予測・長時間3D評価。基本方針・本番firmwareは変更しない。
