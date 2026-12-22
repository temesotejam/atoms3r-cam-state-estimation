# 050: 公開棄却を含む全SAD探索量の診断
2026-12-23 JST。開始main 822c4c2fc44c55cfabde99983bed87f62b0606a3。README、AGENTS、PROJECT_POLICY、TINY_NN、索引、049、shared_patch_consumer、patch_halo_tracker、sparse_sad、camera_diagnostic、既存host試験を確認。049 CI run 51107542635 全14 job success（host/ESP32 build、実機ではない）。

## 問いと変更
従来のpatch_diag sad_candidates/retriesはpublish callbackでのみ加算される。探索後の参照capture失敗、epoch変更、期限超過、全点棄却では実際に実行した探索が欠落し得る。trackerは各点の初回・再探索・逆探索の候補数を棄却含め既に集計している。新しい任意のWorkDiagnosticsをpoll/pollGridの末尾引数として追加し、毎回初期化、track直後（公開判定前）に値コピーする。画像やロックを保持しない。既存のsad_candidates/retriesは意味を維持し、sad_batches、sad_candidates_total、sad_retries_totalを同一ログ窓に追加。差分 total - published が観測非公開ペアの探索量（公開ペア内の失敗点も両者に含まれる）。ranはtrack呼出の意味で、探索0件でもtrue。retriesは再探索呼出数（実候補0もあり得る）。既存比較envの推定・採否条件は変更しない。

## 理論上限・反例
8x8パッチ、r2=25候補、r4=81候補、逆r2=25候補、16点、再探索最大4点。候補上限16*(25+25)+4*81=1124/frame、64画素/候補で71,936絶対差累積/frame。10Hzで719,360、30Hzで2,158,080画素比較/s。1画素比較10 cyclesという過去の仮定なら3.0ms/frame、2コア合計10Hz 1.499%、30Hz 4.496%。コピー/勾配/制御/PSRAM/割込みは別、cyclesは仮定。正常16点r2往復=800候補、同じ探索後にepoch等で棄却すれば旧計数0・新計数800（51,200画素比較）。例えば10ペア中5ペアがその理由で棄却されれば旧4000、新8000、旧は50%過小。この例は理論で実測分布ではない。
WorkDiagnosticsは論理4B、窓のuint32_t 3個=12B、追加画像0B。ABI/stack/ログ時間は未測定。既存1秒窓・768Bレコードを維持。カウンタは既存単独patch task所有。旧値と新値の差、ログdrop、wall timeを比較する。wall timeはプリエンプションを含みCPU余力ではない。

## 検証
既存C++回帰に no_frame/seed/duplicateでゼロ、正常800、capture失敗/epoch変更/期限超過で公開なしでも800、grid no_frame初期化を追加。ローカルgit DNS失敗のため新C++実行・ESP32ビルドは未確認。CI既存host試験で検証予定。実機、実画像、精度、CPU余力、追加ログ負荷は未検証。次はCI確認、core別有界負荷probe（期限達成率と処理量、idle率と区別）、事前二重利用回避。基本方針・姿勢補正は変更しない。

## 一次資料
- https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz dual core、2026-12-23確認）
- https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/kconfig.html （FreeRTOS runtime statsの時計/overflow制約、2026-12-23確認）
- 固定基準 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/822c4c2fc44c55cfabde99983bed87f62b0606a3/include/sparse_sad.hpp 、同commit include/patch_halo_tracker.hpp と include/shared_patch_consumer.hpp。
