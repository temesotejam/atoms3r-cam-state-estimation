# 030: 参照世代の整合性と独立した画像ペア・結果期限
2026-12-22 JST。開始main 0e7bada3460631790c75b663288e0968423b28bd。README、AGENTS、PROJECT_POLICY、TINY_NN、research/README、029、camera_pair_gate.hpp、patch_halo_tracker.hpp、camera_diagnostic.cppの関連箇所を確認。029 CI run 50866733726 全10 job success: https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/50866733726 。

## 問いと原典
10Hz画像補正でも前フレームの参照パッチを正しい世代として使い、処理の遅れやリセットをまたぐ結果を拒否できるか。
- 固定開始mainの https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/0e7bada3460631790c75b663288e0968423b28bd/include/camera_pair_gate.hpp は stamp-prev と now-prev の双方を100000us以内に制限する。10Hzでは20ms受信遅延で now-prev=120ms となり全ペアを拒否する。参照時刻もobserve内で先に更新するため、captureの成否と自動的には一致しない。
- 同じSHAの include/patch_halo_tracker.hpp は参照時刻・世代を管理せず、再探索上限は1呼出し単位。src/camera_diagnostic.cpp の probePair は共有フレームの sequence/driver_us/received_us とepochを受ける。現状は診断であり融合なし。
- Espressif ESP Timer公式: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/esp_timer.html （現行文書の1us時間分解能を参照。固定SDKの実効同期精度を保証しない）。
- Li & Mourikis, ICRA 2013 https://doi.org/10.1109/ICRA.2013.6631398 （カメラ・IMU観測時刻の不一致と時間校正）。VersaVIS原著 https://doi.org/10.3390/s20051439 （露光、フィルタ、OS等による時間差）。期限判定は時間校正の代替ではない。外部コード移植なし。

## 設計案
単一カメラownerのホストモデル。minPair=0（間引き時は別指定）、maxPair=140ms、maxInputAge=50ms、maxResultAge=50msを暫定値にする。ペア長 t1-t0、現画像年齢 now-t1、結果公開時の年齢 now_publish-t1 を独立判定。画像の時刻は共通時計上のdriver時刻で露光中心未校正。10Hz/30Hz共通で試すが、実測後に設定を分けてもよい。140msは10Hzの40ms余裕を持たせる一方、10Hzで1枚落ちると200msになり再seed、30Hzでは133msまで許容する。大きな画像変形や並進を許容する保証ではない。
beginでsequenceを消費し、参照seq/時刻/epochを固定したtokenを返す。重複・逆順・並行beginを拒否。間引き時は参照bankを更新しない。candidateでは旧bankで追跡してから同じ現画像から全slotを再captureする。finishで成功した場合だけ参照世代を更新。単一bankの部分上書き失敗では旧bankも使わず全体を無効化する。epoch変更、時刻異常、期限超過で再seed。publishは最新候補のtoken、epoch、順序、年齢を再確認し一回限り受理。新しい有効sequenceをbeginしたら古い公開候補を取り消す（間引き含む保守的方針）。resetはbank/保留/公開候補を破棄、sequence時計自体の再起動はサービス全体の再初期化を要する。
C++化では画像リース中にtrack 1回→capture→finish、失敗時clearを実行し、結果公開とepoch再検証は同期区間内で原子的に行う。モデルは実際のbank・リース・排他・IMU連続性確認を実装しない。実装時は姿勢ペア問い合わせの失敗理由、フレーム選択、全slot同一世代、カメラ再初期化を統合すること。

## ホスト実行（JavaScript）
tests/frame_reference_deadline_model.js の関数をホストJS環境で実行、3042 assertions PASS。101フレーム/条件、3周期×6遅延、各条件の100ペア候補を比較。整数us周期を使用、受信時即時処理・epoch一定・capture成功の理想条件。以下は観測ペアの採用数であり画像追跡成功数ではない。

| 周期 | 遅延ms | 旧ゲート | 新モデル |
|---|---:|---:|---:|
| 10Hz | 0 | 100 | 100 |
| 10Hz | 10/20/40/50（各） | 0 | 100 |
| 10Hz | 60 | 0 | 0 |
| 20Hz | 0/10/20/40/50（各） | 100 | 100 |
| 20Hz | 60 | 0 | 0 |
| 30Hz | 0/10/20/40/50（各） | 100 | 100 |
| 30Hz | 60 | 100 | 0 |

追加の境界試験: 重複、busy、部分capture失敗からのseed、epoch変更前後、期限超過、公開重複、新候補による旧候補の失効、reset、30Hz入力の10Hz相当間引き、長いgap、同一timestamp。公開検査の拒否条件は独立呼出しで検査（時刻を進めた連続実機スケジュールではない）。旧方式は固定ヘッダの条件式を正常連続フレームに適用したモデルでありC++実行ではない。
20ms受信遅延なら50ms期限までの処理・公開余裕は30ms。SAD上限71936比較、10cycle/比較、240MHz仮定の2.997msを差し引くと約27msだが、他の処理・スケジューリングは未算入。参照bank 2496B（029 PC sizeof）を維持し、画像全体の追加コピーなしの設計案。C++管理情報は例えば16個の64bit値なら128B相当、フラグ・alignment・同期・stack別。実際のsizeofではない。ゲートはO(1)の整数比較のみ、仮に10us/フレームなら30Hzで全2コア0.015%（CPU実測なし）。追跡を10Hzにすれば029のSAD理論負荷は4.496%から1.499%へ下がるが、視差・パッチ変形・予測残差は増える可能性がある。精度の測定は未実施。

## 次
既存ファームウェア、CI、基本方針を変更しない。次回はC++ゲートとホスト回帰、単一bank/共有リースの接続、epochと公開の原子的判定、空間分布を考慮した再探索、相対回転推定。実画像、実機CPU/RAM、10Hzの追跡性能、物理同期、姿勢精度は未検証。
