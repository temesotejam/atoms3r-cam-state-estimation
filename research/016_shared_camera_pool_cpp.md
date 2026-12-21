# 016: 共有画像プールのC++所有権基準とI2C分離
2026-12-21 JST。開始時main 57e12392bf6289d6aa8f6457f6fbadbeabc5162c。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、014、015、camera_diagnostic.cpp、platformio.ini、CIを確認。既存ファームと基本方針を維持。

## 前回CIの実結果
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50727026338
4ジョブ全てsuccess（host、IMU firmware、camera-y8、camera-yuv）。Arduino 2.0.16 (PIO 3.20016.0)。カメラビルドログ: Y8 RAM 23,332/327,680B、Flash 324,753/3,342,336B、YUV RAM 23,332B、Flash 324,757B。単独ファームの静的サイズであり、同時使用時の実行時RAMや取得可否は未測定。

## 問いと実装
014のC+2スロット方式を誤解放や予約取消を拒否する固定容量C++11 APIにする。include/shared_camera_pool.hpp はメタデータのみ、画像実体は外部固定領域。reserve -> 排他外コピー -> publish、またはcancel。acquireは最新メタデータとリースを返し、releaseまで読み取り専用。最新・保持中を予約しない。64bit単調チケットを予約と各リースごとに発行し、同じ画像を同じ利用者が再取得しても古い解放を拒否。別プールのチケットも拒否。枯渇時再発行しない。sequenceは公開識別子で連続フレーム番号ではない。drainedは停止後の確認であり新規取得を禁止しない。停止/再構成時は外部で新規呼出しを禁止し、全リースと書込みを回収してから破棄。強制解放不可。チケットのコピーや生ポインタの寿命は呼出し側契約。プールの寿命をまたいでチケットを使用しない。
内部同期なし。全呼出しを同じ外部ロックで直列化、画像アクセスは排他外。ESP-IDF SMP原典 https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html : コア間排他には共通spinlockを使い、排他区間にブロッキング処理を置かない。ロック実装・並列処理・実カメラ統合は未実施。
tests/shared_camera_pool_host.cpp に異常解放、二重予約、取消、同一画像再取得、別プール、2読者停止の3/4枚比較、固定seed 100000操作の回帰を追加しCIに登録。コミット時点では新規C++実行結果未確認。

## 資源予算（理論）
4スロット×24Bの時刻/識別子、3チケット（32bit pointer, 64bit id, 2 index; 16-24B程度/個）、serial 8B、latest 1Bとpadding。約160-200Bのメタデータを想定、正確なsizeofはホスト/ESP別計測。実画像はY8 76,800B、YUV422 153,600B、driver1枚追加で96,000/192,000B。1予約の最悪比較は4×2=8読者確認＋4最新判定。30fps、各利用者も30Hzなら通常reserve/publish/acquire/releaseが合計180回/s。仮にロック含む各操作5us CPU時間なら900us/s、2コア合計0.045%。待ち・競合・コピーは別。コピー10 cycles/B仮定では30fps Y8 1.2%、YUV 2.4%。精度改善の実験ではなく鮮度・欠測の管理が目的。

## バス競合
M5Stack公式 https://docs.m5stack.com/ja/core/AtomS3R-CAM : BMI270 SDA45/SCL0、GC0308 SCCB SDA12/SCL9。固定M5Unified https://github.com/m5stack/M5Unified/blob/8108bfad04a20ff4e57c0751f62dd6fdf6b137a6/src/M5Unified.cpp のAtomS3RCam行とI2C初期化: 内蔵I2C_NUM_1、外部I2C_NUM_0（別ピンの場合）。現camera_diagnostic.cppはSCCB port0指定。IMUとSCCBは異なる物理ピン/コントローラを使える見込み。ただし同版の機種判定がGC0308のSCCBピン12/9とXCLK21を操作するため、M5.beginをカメラ初期化より先に行い、初期化後に機種再判定しない案。外部I2C GPIO1/2はport0でカメラと競合し得るため同時利用未保証。旧ドライバのport指定解釈・外部I2Cの実初期化/解放経路を次に監査。タスク分離でもDMA/割込み/PSRAM帯域競合は残る。
次回: CI結果確認、外部I2CとSCCB初期化詳細監査、共通ロックと固定PSRAMへの接続、IMU併用時の100Hz期限/画像10Hz/CPU余力の計測準備。実機未接続。
