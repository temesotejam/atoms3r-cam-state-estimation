# 029: C++固定容量参照ハローと有界追跡の統合基準
2026-12-22 JST。開始main e0e83d0e88b0f45717bf96311a5ff74be0893cca。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、028、既存SAD、JSモデル、CIを取得して確認。

## 問いと一次資料
028の局所前後整合と再探索予算を既存C++11 SADの上に実装し、前画像バッファの上書き後にも同じ結果を得られるか。
- Kalal, Mikolajczyk, Matas, ICPR 2010, https://doi.org/10.1109/ICPR.2010.675 ; 著者所属大学の公開記録 https://dspace.cvut.cz/entities/publication/4f34fd8a-dffe-4857-96c2-42ed3d5a8449 を再確認。順逆軌跡差による失敗検出の考え方を参照。論文の実装・精度の再現ではない。
- 既存 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e0e83d0e88b0f45717bf96311a5ff74be0893cca/include/sparse_sad.hpp (blob be00a6f0928957b50ab49b755590ee64267f6f6b) を変更せず再利用。
- 比較対象 https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/e0e83d0e88b0f45717bf96311a5ff74be0893cca/tests/patch_halo_budget_model.js 。外部コードの移植、追加依存なし。

## 実装
PatchHaloTrackerは16個の12×12 Y8タイルと座標・有効フラグを所有。8×8左上を基準に周囲2pxをコピーし、元画像へのポインタを保持しない。無効captureは指定slotを無効化。現画像はtrack中だけ借用する。r2→必要時r4、最大4点/呼出し（引数が4超なら切り詰め）。逆方向r2、元の(2,2)と厳密一致のみ採用。weak/invalidは再探索しない。結果にSAD候補実数・再探索・採用・予算棄却/順逆失敗を記録。先着順と0px許容は028の比較条件を保持。
契約: 単一owner/task、同じ参照フレームから全slotをcaptureし、世代変更時clear、1画像ペアにつきtrackを1回だけ呼ぶ。フレームID/時刻・リース/同期・自動更新を管理しない。繰返し呼出しにはフレーム全体の上限を保証しない。slotポインタは次のcapture/clearまでの借用。現画像は処理中immutable。

## ホスト実行結果
g++ Debian 14.2.0、C++11 -O2 -Wall -Wextra -Werror と -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie で両方PASS。ローカルgitはDNS失敗、取得済みSADヘッダを再現しgit hash-objectが既存blobと一致することを確認。新規コードもGitHub再取得blobと一致。
160×120 Y8、stride164（4B padding）、seed1234567、整数平行移動 dx/dy -3..3、49ペア×16点、028と同じ人工予測誤差。capture後に元画像配列全体をゼロで上書きして追跡。広域単独784/784正解・63504候補、有界追跡686/784正解・98予算棄却・誤採用0（この条件のみ）、52626候補、再探索196回、最大1074候補/ペア。JSモデルと一致。0予算では10点/ペア採用。短バッファ、画像端、極端な整数座標、無効slot、弱模様、逆方向1px不一致の拒否もPASS。別位置への同一パッチ貼付が誤採用される反例も再現したため、局所FBだけでは物理対応の保証なし。
ホストsizeof: bank 2496B、batch 580B、pred[16] 192B、合計3268B（スタック一時領域・画像を除く）。画素のみ2304B、160×120の参照画素全体19200B比88%減。既存PSRAMプール容量は変更していない。
実行カウント: 3,368,064対4,064,256画素比較、17.13%減。上限16×50+4×81=1124候補=71936比較/呼出し。10cycle/比較・240MHz仮定で最大2.997ms、30Hzで2コア全体4.496%、10Hzで1.499%（片コアではそれぞれ約8.99%、3.00%）。理論でありコピー・勾配・予測・タスク/メモリ帯域等を含まず、実際のWCETではない。

## 保存・次
既存ファームウェアの動作は変更しない。CIホスト回帰に新規テストを追加（コミット dad3c293ee344715574f293883aa9076c1b989b6、結果は未確認）。次は参照世代/時刻契約をカメラ側に接続し、10/30Hzのペア間隔と結果期限を独立に設定する。再探索優先順位は空間分布/品質を考慮する比較、実画像の照明・変形試験、相対回転推定、CPU余力プローブを進める。ESP32実行、実機CPU/RAM、実IMU予測、同期、姿勢精度、実画像は未検証。基本方針・目標は変更しない。
