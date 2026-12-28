# 181: 同一bootのowner寿命handle・固定容量envelope C++

2026-12-29 JST。開始main 5b810a001af7589223e5666ad82c6fc305356814。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、#180と実thermal ingress/stop FIFO/pose snapshot/retained slotを確認。#180の設計を独立候補として実装し、本番・既存ABI・CI・基本方針は変更しない。

## 実装
include/clone_thermal_owner_lifetime.hpp: 外部直列化された長寿命supervisorのOwnerLifetimeCounter<>が非zeroの64bit IDを発行、最大値で以降の発行を拒否。counterのcopy/move/resetを禁止。producer/worker作成時に配るhandleからstampし、private tag/payloadの固定容量envelopeを作る。無効handleからは無効envelope。matches/copyFor/dispatchは受信側のhandleで照合し、不一致なら出力を書き換えずcallbackも呼ばない。既存epoch/seq/ticket/age/stop fenceはcallback側で別途検査する。dispatchはID検査通過を示すだけでcallback内の処理成功を意味しない。参照のescapeは禁止。動的確保なし。64bit比較の原子性やcross-core排他は提供しない。現行ownerのhandleで旧raw payloadをstampし直す誤用は検出できない。counterを再構築するとIDが衝突する反例も残る。boot跨ぎのdomain、退役証明、queue drain、stop ACK、メモリ所有権は別問題。

## ホスト実行（実測）
tests/clone_thermal_owner_lifetime_host.cpp のデフォルトfixtureモードをg++ -std=c++11 -Wall -Wextra -Werror -pedantic -O2 -Iinclude で実行。別ビルド -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie でも同一試験PASS。両方で6 payload型×17×17=1734条件、96一致/1638不一致、callbackは一致時のみ実行。8bit counterの全255発行ID×255照合=65025条件、255一致/64770不一致、拒否時out sentinel維持、最大値後4回の発行拒否。8bitは枯渇時の分岐を網羅する試験用であり、64bit全域を網羅したわけではない。invalid stamp、counter再生成によるalias、新handleによる再stampの反例も確認。合成データの決定論的な直列試験であって、実機や並行処理ではない。

ローカルGit接続はDNSエラー。実型依存を取得してビルドする代わりにサイズ相当fixtureを採用。実record/ACK/snapshot/prediction型を使用する -DASE_LIFETIME_REAL_TYPES モードは用意したが未コンパイル。実型へのpreflight接続と実stop fence/ingressの状態不変回帰は次回。ローカルでテストしたheader/testのgit blob SHAは64758c50c9bbcb13a99a7cb290474f44c2673047 / b381ca2fdd81d012937659dd60e9e9a1fea4df1e、mainから読み戻し一致。コードcommit e41c684702cce0f90f22998973b70e8dae363fd2、試験commit c9969aabeea6f4e0150c2d16287c8f7dd92d5a8e。

## 資源・精度
PC sizeof実測: counter 8B、handle 8B。fixture record 64→72B、ACK32→40B、snapshot96→104B、prediction72→80B、gap16→24B、completion32→40B。実型とESP32-S3 ABI未測定。16件FIFOのpayload増分は同一配置を仮定して128B。追加画像バッファ0、動的確保0、FP演算0、ID照合O(1)、payload copyはsizeof(T)相当。400Hz ingress+400Hz publish+1kHz readerで各100cyclesと仮定すると180000cycles/s、240MHz×2の0.0375%、片core0.075%。メモリ転送増分14.4kB/s（各8B一方向、queue再copy等別）。同期・callback・既存検査費用やstack、実際のcycleは未測定。姿勢角誤差そのものの改善ではなく、旧データの誤採用防止。失効・再初期化時の可用率への影響は未測定。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、2026-12-29確認）
- https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32s3/api-guides/freertos-smp.html （SMPで割込禁止だけでは排他にならない、2026-12-29確認）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/5b810a001af7589223e5666ad82c6fc305356814/include/clone_thermal_imu_ingress.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/5b810a001af7589223e5666ad82c6fc305356814/include/clone_thermal_stop_fifo.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/5b810a001af7589223e5666ad82c6fc305356814/include/clone_thermal_pose_snapshot.hpp
外部ソース転載なし。上流SDKコミット未固定。

## 次
実型モードをビルドし、旧record/ACK/gap通知で新ownerのhistory/fence/slotが変化しない統合回帰を追加。producer handleの退役とboot domain、実RTOS、161回帰、168 coalescing、実nominal kernel、CI/ESP32-S3ビルド、実機は未検証。
