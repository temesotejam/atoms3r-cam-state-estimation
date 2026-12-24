# 098: owner姿勢対から凍結D/Cとworker射影を共有
2026-12-25 JST。開始main f1875681f2e6a2b9518c4cf486fc4d4605a02c38。README/AGENTS/PROJECT_POLICY/TINY_NN、索引、061/097、rotation_prediction、shared_patch_consumer、patch_rotation_map、clone_visual_jacobian、owner transaction/mailbox/lifecycle、CIを確認。097 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51622494709 全24ジョブsuccess（実機ではない）。
## 問いと監査
現状の診断workerは独自historyからq0/q1を補間しRotationPredictionを生成する。一方ownerのQR更新はdispatch時点のD/Cを凍結する。補正後の参照姿勢や固定遅延のownerと独立IMU履歴の姿勢が異なれば、同一画像世代でも予測座標・QR右辺とJacobianの線形化点が不一致になる。既存061の導出 D=C R1^T R0 C^T、右誤差の残差 H=B[D C,-C] を変更しない。
原典 https://arxiv.org/abs/1711.02508 （Solà、2017）、https://docs.openvins.com/fej.html （左誤差のため式を直接移植しない）、https://docs.m5stack.com/en/core/AtomS3R-CAM （240MHz×2）。2026-12-25確認。外部コード移植なし、上流SHA未固定。
## 実装
include/clone_pose_projection.hpp: ownerが同一時刻のnominal reference/currentと校正ciからD/Cを構成、妥当性検査後だけ出力更新。seedではcallerがref=currentを渡す。workerはticketのDそのものからK D K^-1を作り、別historyを再参照しない。CはJacobian用。intrinsicsはticket校正IDと一致するcaller契約。失敗はvalid=false。既存RotationPrediction APIと既存診断ファームは変更せず、新規adapterを独立追加。時刻/epoch/bank/校正の照合とlease解放ACKの実worker接続は未実装。これ自体はFEJ全時系列整合性の証明ではない。
## 定量思考実験
JS倍精度計算、焦点145px、画像中心からu=±70,v=±50と0の9点、単一軸カメラy回転で誤った線形化点の差を模擬。中心変位=f tan(delta)、9点最大は透視除算で計算。
|差 deg|中心 px|9点最大 px|
|---:|---:|---:|
|0.25|0.633|0.789|
|0.5|1.265|1.581|
|1|2.531|3.177|
|2|5.064|6.412|
|5|12.686|16.508|
仮定焦点・合成値であり校正・実画像・姿勢精度の測定ではない。1度でも中心2px探索を超える反例（丸めやパッチ形状の影響別）。
## 回帰・資源
tests/clone_pose_projection_host.cpp: 600姿勢組、各9画素候補、非単位外部回転、共通world回転、q符号、既存射影との比較、無効入力、1度反例。CIに追加。ローカルGit DNS失敗、この回はC++実行未確認（上記JS計算のみ実行）。D/C 72Bは既存snapshotに含まれるため追加永続領域/画像バッファ0B、owner一時D/C 72B、worker行列a 36B（その他スタック別）。相対quatは3積(48乗算、36加減算)＋正規化、行列2個とSO(3)検査、worker射影は6除算・固定演算。仮に追加3000cycle/画像なら30Hzで全体0.01875%、実cycle未測定。視覚精度向上は未実証。
## 次
新CI確認、実workerが要求と完全一致する画像だけ処理し同一Dで追跡→QR→lease解放後ACKを返す接続、撮影通知/gyro bracket、遅延融合から最新姿勢への予測、長時間3D評価。基本方針不変。
