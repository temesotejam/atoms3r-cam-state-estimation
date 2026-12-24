# 104: 固定容量C++ gyro履歴と欠落preflight
2026-12-25 JST。開始main a532eab57a5e436a0c6d466b70c1e3d628d3a25d。README/AGENTS/PROJECT_POLICY/TINY_NN、研究索引、103と実atomic/owner/CIを確認。103の最終コミットにpush workflow runなし（GitHub API）。102のCI成功は103に記録済み。

## 問い・原典
撮影時刻までのgyro区間を、固定RAMで補間・事前検査し、欠落時に部分的な状態更新を防げるか。OpenVINS公式 https://docs.openvins.com/classov__msckf_1_1Propagator.html の両端補間、https://docs.openvins.com/gs-calibration.html の時刻校正の必要性を2026-12-25再確認。上流SHA未固定・コードコピーなし。既存実装 include/clone_atomic_propagation.hpp blob 3bb552c2ab0adde7c84cdbe80861f9d1aa37fe26 は時刻一致・20ms上限・区間ごとの原子的伝播を要求する。

## 実装
16サンプルのring、64bit単調us時刻、FP32 3軸rad/s、epochと区間断絶フラグ。時刻差だけをfloatへ変換し、区間の平均角速度を線形補間。欠落フラグは終了側サンプルに付く。正常な5ms間隔でもFIFO欠落が別途通知された区間は拒否する。未知の断絶ではproducerがepochを更新する契約。push拒否時に後続を正常として無条件に挿入しないこと。単一ownerでadvance中の履歴変更禁止。preflightは実コールバックなしで全範囲を検査、成功後に二巡目を実行。区間適用がfalseを返す場合はその区間が未確定であることを要求し、既に確定したprefixの終了時刻を返す。全Pのrollbackなし。実atomicへの接続・epoch/clock同期は次回。ゼロ区間は履歴範囲内かつ2点以上の場合にno-opを許す。

## ホスト実測（合成入力）
Debian x86-64 g++ 14.2.0、C++11、-O2 -Wall -Wextra -Werror -ffp-contract=off、別途 -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie で両方PASS。seed 0x104cafe、5000線形角速度条件、24点投入し8点上書き、開始時刻2^55 us、4–6ms不均一間隔、double解析成分積分との最大絶対差1.6613673e-08 rad、最大15区間。異常・境界・全15区間の適用失敗位置を検査。欠落preflightでcallback 0回、適用失敗時は直前の確定時刻を返した。ホストsizeof 400B。これはSO(3)回転積分の精度ではない。非可換回転、共分散、実機は未検証。
試験時blob: header 22dd06e7ca8d54ab8c1722f2d0e9512c6500f9f9、test bebf4b78beade731b4c944eb300f75fdc5bb7a6c。

## 計算資源（理論/仮定）
200Hzで保持範囲75ms（理想周期）。16×24B + 管理16B = 400B（ホスト実測、ESP32-S3 ABI未確認）。追加画像0B、動的確保なし。最大15区間×2巡=30区間評価、各区間の3軸補間は概ね6乗算・3加算、alpha共通の除算1回と減算1回、有限性検査等は別。通常200Hzの伝播に30Hzの撮影時刻分割が毎回1つ入るなら最大230伝播/s。区間分割の追加負荷は1.5*T %（T=1回の伝播ms、2コア合計）。履歴補間自体が仮に1000 cycles/区間評価なら最大30×30Hz×1000/480MHz=0.1875%（限定的な試算、実測ではない）。実機OS・同期・F/Q等を除く。画像処理との競合も未測定。

## 次
実propagateCloneAtomicと接続する回帰で、clock一致、途中数値異常、任意軸回転、F/Q/Pを検証。producerのFIFO欠落と露光時刻校正、owner dispatch、期限処理と遅延状態から現在への姿勢予測、長時間雑音付きNEES/NISへ。基本方針・既存ファームウェア設定は変更しない。ローカルGitはDNS失敗、GitHub連携で保存。
