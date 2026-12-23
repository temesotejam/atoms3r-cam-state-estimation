# 061: 3D相対回転cloneヤコビアンと遅延観測
2026-12-23 JST。開始main 88a1ba6e67ea1e147a15f9fa8104b04e9db73fa8。README/AGENTS/PROJECT_POLICY/TINY_NN、全進捗索引、057/060、rotation_prediction.hpp、rotation_map_observation.hpp、visual_information_qr.hpp、timed_visual_candidate.hpp を確認。060 CI run 51236879007 の22 jobsすべてsuccess（https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51236879007）。実機未接続。

## 原典・問い
- https://arxiv.org/abs/1711.02508 （Solà 2017、右側局所誤差と誤差状態KF）
- https://docs.openvins.com/fej.html （絶対yaw等の非可観測方向に対する線形化整合性。OpenVINSの左誤差規約をそのまま流用しない）
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core）
外部コード移植なし、上流commit未固定。既存の回転規約に合わせて独立に導出。時刻付き視覚QR候補を9状態へどう接続し、遅延時の誤補正をどう防ぐか。

## 3D導出
R0,R1はIMU→world、CはIMU→camera、D=C R1^T R0 C^T は参照camera→現在camera（rotation_prediction.hppと同じ）。右誤差 R_i,true=R_i Exp(e_i) を採用。D_true=Exp(-C e1) D Exp(C e0)。したがって左camera-ray残差 delta=Log(D_true D^T) ≈ -C e1 + D C e0。既存QRは B delta=c+noise（白色化、rank r=1..3）なので、状態順 [e1,bias,e0] に対し H=B[-C,0,D C]、innovation=c（同一線形化点の場合）。単位はrad、bias rad/s。姿勢はq←q⊗Exp(e)、両姿勢の注入後は右誤差resetの共分散変換も必要。QR行の符号や座標系を推測で反転しない。
共通world回転gの局所誤差は e_i=R_i^T g、H[e1,0,e0]^T=0。任意の共通world回転でD自体も不変。重力を融合した系では少なくとも絶対yawはこの観測単体で改善できない。単一観測の不変性確認は全時系列のFEJ整合性の証明ではない。bias列ゼロでもPの交差共分散からbiasは更新可能。
clone生成では6状態 P を A P A^T に写す（A=[I6; I3 0]）。同時刻のcloneと現在姿勢は完全相関、初期9x9は半正定値・特異で正常。独立なclone雑音を足さない。伝播はclone固定、現在誤差/バイアスを伝播し交差共分散もFで更新。rank行のS=H P H^T+I_rを解く（Pの逆行列不要）、Joseph形式とresetで数値安定性を保つ案。
既存候補はrefStamp/stamp/epochとQR行を持つが線形化時のDは保持しない。厳密に同じ姿勢対・外部回転でのみそのまま利用可能。D_oldからD_newに変わった場合は小角近似でc_new≈c-B Log(D_new D_old^T)、大きな変化は再線形化/棄却。選択バイアス、非線形誤差、白色化の校正、動的物体は未解決。候補の診断ログを現姿勢補正に使わない。

## 遅延の反例と設計
観測stamp=t1より現在t2が新しい場合、9状態の現在をt2のまま使ってt0→t1観測をt0→t2として扱うのは誤り。初期候補はt1時点へrollbackしIMU/重力更新を時刻順で再伝播、またはt1 cloneを加えた12状態でt2への交差共分散を保持。後者は現在・bias・t0・t1、観測H=[0,0,B D C,-B C]（各3列、順序に注意）。t1/t0 cloneを生成するには画像時刻のイベント通知または共分散履歴が必要。既存の姿勢のみの履歴では不十分。補正後の参照切替は画像世代と同期し、同一ペアの再利用は禁止。12状態での重複フレーム雑音相関は別課題。
スカラー独立Gaussianの反例（deg^2）：e0分散p=4、e1=e0+d01、e2=e1+d12、独立増分q=.12^2とq2=sigma^2。測定y=d01+n、r=.074^2。正しい現在補正gain=q/(q+r)、間違ったt2観測gain=(q+q2)/(q+q2+r)。正しい現在分散=p+q+q2-q^2/(q+r)。誤方式の実分散=p+(1-k)^2 q+q2+k^2 r、報告分散=p+(q+q2)r/(q+q2+r)。以下のSDは共通初期分散pを除いた現在誤差の値。q2は仮定であり実機測定でない。
|遅延中増分SD deg|正gain|誤gain|正SD deg|誤実SD deg|誤報告SD deg|
|---:|---:|---:|---:|---:|---:|
|0|0.72449|0.72449|0.06299|0.06299|0.06299|
|0.06|0.72449|0.76674|0.08699|0.08719|0.06480|
|0.12|0.72449|0.84024|0.13553|0.13650|0.06783|
|0.24|0.72449|0.92932|0.24813|0.24980|0.07134|
|0.5|0.72449|0.97971|0.50395|0.50523|0.07325|

## ホスト検証
tests/relative_clone_jacobian_model.js、seed61001、非単位R0/R1/Cを1000組、中心差分eps=1e-6 radで6列、有限共通world回転、微小gauge、rank1/2/3の圧縮行を検査。遅延スカラー5条件。JS倍精度ランタイムで 11010 checks PASS。最大ヤコビアン絶対差 1.6360e-10、有限gauge行列差 6.6613e-16、圧縮gauge残差 1.0825e-15。Node CLI別実行、FP32、C++、ESP32実機は未確認。数値誤差は姿勢真値誤差ではない。test commit b2474c507a148f813cd2f886c0925eb2f8691047。

## 資源試算・次回
9x9 float共分散324B、12x12 576B（差252B）、追加画像0B。最大rank3のHは108B/144B（密格納）、H P H^TとP H^Tを共用すると主要積は9^2*3+3^2*9=324 MAC、12状態540 MAC、ゲイン解・Joseph・reset・伝播は別。仮に1観測5万cycleなら240MHzで0.208ms、10Hz全体0.104%、30Hz 0.313%。あくまで仮定。遅延50msで200Hz IMUなら約10周期の再伝播（境界/非同期重力イベント別）、再伝播と12状態の常時伝播の実測比較が必要。C++実装前にcloneの時刻契約、補正後のresetとPSD、QRの残差tail/innovation gateを合成検証する。基本方針・既存ファーム・CI変更なし。
