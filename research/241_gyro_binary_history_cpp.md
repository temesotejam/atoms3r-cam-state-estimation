# 241: 実gyro履歴のbinary-only C++11 A/B
2026-12-31 JST / 開始main 08dc3bb08857414e1418044bee611a398b52447f

## 問い
#240のbinary-only候補を実温度・非温度historyの16標本契約に適用したとき、区間・温度品質・callback失敗prefixを変えずに古い区間の走査を省けるか。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、#229/#230/#240と実2headerを確認。

## 方式
論理ring上の単調時刻に対して、右端がstartより厳密に大きい最初の標本を二分探索（upper_bound）。右端=startの区間は長さ0なので従来もskipする。start=endは従来と同じno-op、start=最古端は探索なし。rangeStatus/preflight、gap、補間、有限性、温度補正、全区間品質、strict判定、callbackを変えない。単一owner前提は同じ。生データ/画像追加なし。研究用Python driverが固定SHAの実headerから一箇所だけ置換し、別namespaceに生成する。本番header/呼出し側は変更しない。原典のSHAが変化した場合は明示レビューまでdriverが停止する。

## ホスト実行
g++ Debian 14.2.0-19、x86_64、C++11。直接gitはgithub.com DNS解決失敗。APIで読んだ実headerを転記しgit hash-objectで両方一致確認。実行: python3 tests/gyro_binary_history_host.py。-O2 -Wall -Wextra -Werror および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie、両方PASS。
各実行962841 query（非温度・温度の各preflightとadvanceを両実装比較）、非温度preflight成功190530、温度成功91865、基準側callback試行652786（失敗callback含む、2履歴合計）。status/count/quality/reached/全callback時刻および3軸float bit一致。各時刻±1us、部分/ゼロ長、範囲外、16標本上書き、uint64上限近傍、epoch不一致、gap、missing/stale、温度差引overflow、callback失敗、温度rebase後1標本と追加pushを含む。PC sizeof 400B/784B（両方式同じ）。基準の線形実装との差分回帰であって独立物理oracleではない。新旧に共通する既存不具合、姿勢精度、全入力契約の網羅は保証しない。極値入力は数値例外検査用で実IMU範囲ではない。
検証済みdriver blob 05310ac7c674de1b1e24c23e608f98c22abf14d7、C++ blob 1634f0a6897efb26622fdf30fa1ff57fdba1ba8b。転記時にC++の改行差を検出し、検証済みblobに修正した。

## 演算予算（理論）
N標本、M末尾区間を要求する正常query。従来はN-1 loop visits、候補はM raw visits + 最大ceil(log2 N)比較。最古端shortcutの比較1回は別、range checks共通。均一間隔で端点一致の例:
|N|M|従来loop|二分比較|候補raw+比較|
|---:|---:|---:|---:|---:|
|16|1|15|4|5|
|16|2|15|4|6|
|16|10|15|4|14|
|16|15|15|0|15|
|126|10|125|7|17|
|126|100|125|7|107|
|126|125|125|0|125|
N126は将来の100ms/1kHz容量検討の理論外挿で実C++容量は16のみ。比較・loop単価は異なる。例えばN16/M1の3 walk（preflight+advance）で比較1回を含め27単位削減、仮に全て100 cycles、10Hzなら27000 cycles/s、240MHz dual-core全体0.005625ポイントにすぎない。最古端では追加guardの分だけ悪化し得る。毎tick維持費0、永続RAM0B、追加画像0B。stack/codeサイズ/実cycleは未測定。短区間検索には有効だが、長区間の実回転/共分散演算は変わらず、総CPU負荷削減の主手段とは限らない。

## 一次資料
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/08dc3bb08857414e1418044bee611a398b52447f/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/08dc3bb08857414e1418044bee611a398b52447f/include/clone_thermal_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/08dc3bb08857414e1418044bee611a398b52447f/research/240_gyro_block_quality_ablation.md
- https://docs.m5stack.com/en/core/AtomS3R-CAM (2026-12-31確認、240MHz dual-core、GC0308最大30fps、C126-CAM/V1B。実機リビジョン未確認)
開始main #240 push CI run 52892245596 completed/success。今回のdriverはCI未登録、今回CI/ESP32/RTOS/実機は未検証。

## 次
実機利用前にtarget cycle/WCETを短・長区間で比較、既存16標本では線形との採用差を慎重に判断。長履歴容量と事前積分D共有/J維持費・共分散・owner確定・backlog/最低視覚頻度、#225/#223/#216/#217/#207統合を優先。基本方針は変更しない。
