# 099: 射影回帰のCI修復と広角・画像外の境界検証
2026-12-25 JST。開始main 600ae2483299970fd3c0b809025387783c3d6c02。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、098、実射影/ヤコビアン/回帰コードを確認。
## 098 CI結果
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51632733272 : 24ジョブ中23成功、host 1失敗。hostログ job 159595782333: clone_pose_projection_host.cpp:43,44 の c/d may be used uninitialized が -Werror によりエラー。元テストは2つのprojectの成功フラグの等値をassertし、oldだけ再実行しており、コンパイラがfrozen側の初期化を保証できない。実機ファームの障害と断定しない。097 transaction 88条件のログは出力されていた。
## 修正
tests/clone_pose_projection_host.cpp で初期値を明示、各projectを1回ずつ実行、両方の結果を保存し等値検査、成功時のみ画素比較、失敗時の出力不変を検査する。既存の警告設定・許容誤差は緩和しない。追加で中心画素のy軸回転-180..180度の361条件を独立doubleピンホール式と比較する。正面でないrayの棄却、画像外8x8パッチの棄却時座標不変・採用時範囲内を検査。製品ヘッダとファームウェア変更なし。
## 実行結果
ローカルGitはDNS失敗。GitHubから取得した4ヘッダ（tilt、rotation_prediction、clone_visual_jacobian、clone_pose_projection）および旧テストをローカルに転記し、全5ファイルのgit blob SHAが開始mainと一致することを確認。g++ Debian 14.2.0、C++11 -O2 -Wall -Wextra -Werror、および -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer で新テストを実行し双方PASS。600姿勢組×9画素=5400比較、旧/新の画素差0、共通world回転のD最大成分差2.68221e-7。361広角条件は正面179、背面/水平近傍182棄却、パッチ306棄却（55採用）、正面中心uの独立double比較最大相対差3.57407e-6。新テストblob 9704680c089aeff74e38bd8223658d0361c22455、commit 6a45ef5157d9be9049b5e95509f9e520a0a6352a。CI全体の再成功はまだ未確認。
## 定量考察
ピンホール中心 u=cx+f tan(theta)、du/dtheta=f sec²(theta)（rad）。仮定f=145px。0/30/60/80/89度で微小角度誤差1度当たり局所感度は 2.53 / 3.37 / 10.12 / 83.93 / 8308.73 px/deg。実際の1度有限変化ではなく微分値。160×120の中心8×8パッチは整数丸め・画像範囲だけで±27度まで採用（整数角度の合成試験）、SAD探索余白や実画像特徴の有効性は別途必要。視野外に巨大な予測座標を生成してもpatch()の範囲チェックで整数変換前に棄却する現実装を確認。実視野・歪み・ローリングシャッター・並進は未検証。
原典（2026-12-25参照）: https://docs.openvins.com/update-feat.html （ピンホール射影）、https://docs.openvins.com/fej.html （線形化整合性、今回FEJ証明はしない）。外部コード移植なし、上流SHA未固定。
製品コード変更なしのため追加RAM/画像バッファ/ターゲット演算/CPU時間は設計上0（ホストテストのみ増加）。実機CPU・精度未測定。実機未接続。
## 次
修復CIの確認、実worker lease/bank ACK・共通D射影/QR接続を優先。撮影通知/gyro bracket、高周期現在姿勢予測、長時間雑音付き3D評価は継続。基本方針変更なし。
