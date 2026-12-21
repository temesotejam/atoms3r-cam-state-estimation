# 031: C++11参照世代・独立期限ゲート
2026-12-22 JST。開始main e34bf380006ce1d30d0b1e3c0c671fd61ef93bec。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、030の記録とJSモデル、旧camera_pair_gate.hpp、CIを確認。

## 問い・原典
030の10Hz対応を固定容量C++へ移植し、参照パッチを保存できたことと画像観測が有効であることを独立管理できるか。
- 旧ゲートとJSモデル（固定開始SHA）: https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e34bf380006ce1d30d0b1e3c0c671fd61ef93bec/include/camera_pair_gate.hpp および https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e34bf380006ce1d30d0b1e3c0c671fd61ef93bec/tests/frame_reference_deadline_model.js
- Espressif ESP-IDF v4.4 ESP32-S3公式timer: https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32s3/api-reference/system/esp_timer.html 。起動後のus時刻、deep sleep復帰でゼロに戻る。これは露光中心時刻・同期精度の保証ではない。時計/sequence再起動時はサービス全体再初期化が必要。外部コード移植なし。

## 実装
include/frame_reference_gate.hpp を旧診断から独立した比較部品として追加。単一camera ownerを前提とし、begin→旧bankで追跡1回→現画像の全slot capture→finish→publish の契約。seqはサービス寿命内で単調増加・再利用禁止。minPair=0、maxPair=140ms、maxInputAge=50ms、maxResultAge=50msは030から継承。90ms minPairの間引きも試験。busy中は別のbeginを拒否。画像時刻は受信・現在時刻以下かつ単調増加。異常やepoch変化では参照無効化、長いgapはseed。間引きでは参照を維持する。
finishで全slot capture成功と有効な観測を別のboolとする。観測失敗でも新しい正常なbankは次のseedとして利用できる。部分capture失敗、epoch変化、処理期限超過はbank全体無効化。呼出側は物理bankもclearすること。公開ticketは一致したpublish試行で成功/失敗を問わず消費し、過去時刻で再試行できないよう030より保守化。finishはbegin以降、publishはfinish以降の時刻のみ許可。resetは処理停止後にownerが呼ぶ。共有状態の排他・epoch再検証と公開の原子性は呼出側に必須であり、このクラス自体はthread-safeではない。画像リース、実bank、幾何観測、補正適用は未接続。時刻の単調性は同一処理内のチェックであり、グローバルな時計異常の監視は別途必要。

## ホスト検証
x86_64、g++ Debian 14.2.0、C++11 -O2 -Wall -Wextra -Werror、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie。両方とも6409 checks PASS。101フレーム×18条件（周期100000/50000/33333us、遅延0/10/20/40/50/60ms）。0〜50msは各100ペア公開成功、60msは各0。合成時刻、処理時間ゼロ、capture/観測成功を仮定した時刻採用率であり、画像追跡精度ではない。50ms受信遅延は処理時間余裕ゼロ。追加試験: busy、誤seq finish、重複、間引き、部分capture失敗、観測のみ失敗、期限切れticketの復活拒否、epoch変更、新beginによる失効、reset、時刻逆行、長gap、設定不正。
再現: g++ -std=c++11 -O2 -Wall -Wextra -Werror -Iinclude tests/frame_reference_gate_host.cpp -o /tmp/frame_reference_gate_host && /tmp/frame_reference_gate_host
ローカル試験ソースのGit blob SHAとmain再取得が一致: header 606186989bcdb9a9dfa08a744e53c15a0f9fc76e、test 09b9160eaa4dbca5bfe24dbe7660e120fc37a66d。CIにホスト回帰を追加（結果は記録時未確認）。

## 資源と限界
PC sizeof gate=144B、Plan=48B。029 bank=2496Bに対するgate単体の追加5.77%、合計2640B（他の作業領域/stack除く）。追加画像バッファなし。O(1)整数比較のみ、動的確保なし。仮に一連のゲート処理10us/frameなら30Hzで片コア0.03%、2コア全体0.015%、10Hzで全体0.005%。実機実測ではない。追跡SAD上限71936比較/frame、10cycle/比較、240MHz仮定なら約2.997ms/frame、10Hzで全体約1.50%、30Hzで約4.50%。10Hzの長い画像間隔で並進残差やパッチ変形が増える点は未検証。
次は単一bankと共有リースの実接続、実epoch公開同期、特徴選択、空間分布に応じた再探索、相対回転推定、CPU余力プローブ。旧ファームウェア・基本方針は変更しない。ESP32ビルド・実画像・実機CPU/RAM・物理時刻校正・姿勢精度は未検証。
