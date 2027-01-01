# 281 固定長IMUイベントリングのC++11実装と実AsyncTilt再生
2027-01-02 JST / x86_64 host合成試験 / 採用保留

## 問い・基準
#280の固定長契約を、既存AsyncTiltへ接続し、上書き後でも保持区間だけを正確に再生できるか。開始main 541403bd226e5810bc9e0a19f9292c69ebb05977。README/AGENTS/PROJECT_POLICY/TINY_NNと進捗索引、#280のモデルと#279試験を確認。既存ヘッダーのローカルコピーはgit hash-objectでasync_imu.hpp=fcfe9b533db9d7fbc9d77a13a8fe2d115720353d、tilt.hpp=94f05cf1b9e693500867fb9caddfbe74885fafbdとGitHub blob一致。

## 実装候補
include/boot_event_ring.hpp: 単一owner、固定配列、明示epoch、連番、独立end cursor、入口gap通知。appendは定数時間、64bit剰余演算を避ける物理headの循環。旧epoch入力は現epochをpoisonしない。現epochのgap/連番穴/重複/時刻逆行/連番overflowはpoison。epoch再利用は禁止（上位owner責務）。
再生は全区間preflight（保持範囲・連番・未来時刻）、候補のコピーへ全イベントを順序通り適用、fresh snapshot確認後に候補へ反映。途中失敗の影響は候補コピー内に限定。補正のfalseも通常逐次処理と同じ意味で扱う。戻り値trueは全イベントが観測補正に成功したという意味ではない。候補と開始cursorの対応は呼出側の契約であり、コードは誤ったseedとの対応を証明しない。独立end cursorをリングのcursorで代用すると末尾欠落を検出できない。実入口での欠測通知・owner watermark生成・BootPermit取消/期限・公開watermark・同期snapshotは未統合。再生成功は公開許可でも物理真値保証でもない。

## ホスト検証（実行済み）
g++ Debian 14.2.0-19、C++11、O2 -Wall -Wextra -Werror、別途O1 ASan+UBSan、いずれもPASS。以下のコマンドで再現:
g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/boot_event_ring_host.cpp -o /tmp/ring281 && /tmp/ring281
g++ -std=c++11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude tests/boot_event_ring_host.cpp -o /tmp/ring281san && /tmp/ring281san

容量1/2/4/8/16/32/64、開始1/100/uint64最大近傍、0〜2N+2イベント、全開始境界、独立end -1/0/+1を比較。通常逐次処理の各境界でAsyncTiltコピーを保存してoracleとした。Gyro/Accel同時刻、無効加速度1.4gを含む。
- 各ビルド109152区間、許可26352（状態時刻/gyro時刻/補正回数/全q成分の数値完全一致）、拒否82800（同じ公開状態と補正回数を維持）、判定不一致0。
- 追加境界試験: 古いepoch、欠落、重複、時刻逆行、入口gap、未来時刻、連番overflow、20ms超gyro gapで候補を破棄。単一ownerでの合成試験のみ。
- #280のJSモデルの範囲判定を実C++で再現したが、全入力分布・実機・並列性は未検証。状態の全バイト比較はしていない。

## 資源・トレードオフ
PC sizeof: BootEvent=24B、BootCursor=16B、BootEventRing<32>=1072B、<64>=2096B、AsyncTilt=104B。32slotは各32B（明示seq込み）、管理48Bで#280の概算1056Bより16B増加。再生一時候補104BとAsyncPoseState（32B相当、コンパイラ最適化・スタック実測なし）、追加画像0B。ヒープ確保なし（試験oracleのみvector使用）。append O(1)、再生2走査 O(k)、最大32または64イベント。
ジャイロ1kHz+加速度400Hz固定周期を仮定、32slot平均22.86ms、64slot平均45.71ms。64slotへの拡張は1024B追加。FIFO burst/backlogによる保持時間の減少に注意。32イベント×500〜2000cycleの伝播部分を仮定すると240MHz片coreで66.7〜266.7us、10Hz再生で2core合計0.033〜0.133%。64slotなら2倍。100cycle/append×1400Hzなら0.0292%。preflight・コピー・snapshot・時計・排他・割込み負荷は含めず、実機のWCETではない。物理姿勢の精度は未評価。

## 原典
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/541403bd226e5810bc9e0a19f9292c69ebb05977/include/async_imu.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/541403bd226e5810bc9e0a19f9292c69ebb05977/include/tilt.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/541403bd226e5810bc9e0a19f9292c69ebb05977/research/280_boot_event_ring_contract.md
- https://docs.m5stack.com/en/core/AtomS3R-CAM (240MHz dual core)
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html (SMPでは片core割込み禁止のみで共有資源を保護できない)
外部コード転用なし。外部資料commit未固定。Git直接接続はDNS失敗、GitHub APIで取得・更新。

## 次回
候補と開始cursorの一体化、独立owner watermark・入口gap生成、BootPermit期限/取消と連続状態公開の統合、同期snapshot、初期P、3D/1kHz・カメラ特徴共有。実機未接続、CI/ESP32ビルド未実行。基本方針/本番ファームウェア/既存ヘッダーは変更なし。
