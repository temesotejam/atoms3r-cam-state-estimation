# 033: 共有リースと単一参照bankのC++接続（診断候補）
2026-12-22 JST。開始main 157f2da59cd575b137db5e112a9afc0c2aa3aad3。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、032、031、既存locked_camera_pool、shared_camera_pool、frame_reference_gate、patch_halo_tracker、sparse_sad、rotation_prediction、continuous_pose_history、tilt、camera_diagnostic、CIを確認。031のpush workflow検索は空配列、成否未確認。

## 問い・一次資料
共有画像を借用中にIMU回転予測とSADを1回実行し、参照bank更新と観測候補の公開を安全に分離できるか。
- 固定開始SHAの既存実装: https://github.com/temesotejam/atoms3r-cam-state-estimation/tree/157f2da59cd575b137db5e112a9afc0c2aa3aad3/include
- M5Stack公式 https://docs.m5stack.com/en/core/AtomS3R-CAM : 240MHz dual-core、8MB PSRAM、GC0308最大30fps（公称、今回実測なし）。
- 032で確認済みの同期設計原典 https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html 。外部コード移植なし。

## 実装と境界
include/shared_patch_consumer.hpp: 単一owner、QQVGA Y8 packed専用、外部選択16点、校正値はcallerから渡す。lease内でbegin、確定姿勢pair、回転射影、追跡1回、旧座標の値コピー、全slot capture、finish。部分capture失敗時は物理bankも無効化。重複/skipは画素処理なし。姿勢pairが未確定なら観測なしでも新bankを保存可能。lease解放後に時刻取得、history.withCurrentとgate.publishでepoch/期限を検査し、短い値コピーcallbackのみ実行する。公開時刻はlock取得前のsampleなので、lock待ちを含めた厳密な期限保証ではない。後段の消費時は同じepoch/現在時刻を再検証する必要がある。本部品は診断対応点を返すのみで、融合補正や実mailbox、独立taskは未実装。1点以上の対応を診断候補と呼ぶが、幾何学的信頼性を意味しない。実機校正値は未確定。固定16点はhost試験用、実環境の特徴選択は別途必要。

## 検証計画と実施状況
tests/shared_patch_consumer_host.cpp: 実既存pool/history/gate/trackerを使用するC++11回帰を追加。合成平行移動1px、静止IMU、16点、重複、部分capture失敗、lease解放後reset、lease解放後期限切れをassert。期待値16対応、800候補（25+25×16）、再探索0。CIに追加。今回ローカルgit DNS失敗のため既存ヘッダのローカル取得/コンパイル未実施。新規試験結果はCIで確認するまで未確認であり、期待値を実測としない。
再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -pthread -Iinclude tests/shared_patch_consumer_host.cpp -o /tmp/shared_patch_consumer_host && /tmp/shared_patch_consumer_host

## 資源（理論/過去PC sizeof）
永続bank2496B+gate144B=2640B（過去PC sizeofの和、今回のsizeof未測定）。新規対応記録は論理32B時刻類+160B対応点+4Bカウンタ=196B、alignment別。一時予測192B、batch580B、画像コピー追加0B、既存SAD局所stack/姿勢pair/呼出しstack別。最大71936画素比較/frame、10cycle/比較と240MHzの仮定で2.997ms/frame、10/30Hzで片core3/9%、2core合計1.5/4.5%（SADのみ）。16点が全て狭探索成功なら800候補=51200比較、同仮定2.133ms、10/30Hz全体1.067/3.2%。CPU実測・保証ではない。1pxは焦点145px、画像中心・小角度の純回転近似で約0.395度相当だが今回の合成移動は並進であり姿勢精度を示さない。

## 次回
新CI結果確認・不具合修正、独立consumer比較env、校正未確認時の診断限定、特徴選択と幾何整合、相対回転推定、CPU余力計測。既存firmwareと基本方針は変更なし。実画像・ESP32実機・同期・実際のCPU/RAMは未検証。
