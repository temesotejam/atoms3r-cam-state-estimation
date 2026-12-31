# 245: 時間block後の弱い相対姿勢innovationと桁落ち
2026-12-31 JST / 開始main c25c5ebc1f63cb15fde6da0b807c3f88c36cc9dc

## 問いと確認
README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、#065/#088/#243/#244、現行clone_block_propagation.hppとclone_joseph_update.hppを確認。#244 push CI照会は0件、成功不明。#244の全体相対Frobenius誤差が小さくても相対姿勢の弱分散が失われる可能性を、zero-rotation単軸の解析解で切り分ける。既存のJoseph更新やゲート前snapshotを変更しない。M5Stack公式の240MHzデュアルコア・カメラ最大30fpsを再確認。

## モデル
参照clone c と観測時刻の姿勢 o が初期に完全相関（共通分散 C、cross C）。初期bias誤差は独立、分散 b。名目回転ゼロ・同軸・観測まで途中更新なしで e_o'=e_o-dt*e_b、e_c'=e_c。相対誤差 d=e_o-e_c は d'=d-dt*e_b。独立連続白色角速度・bias雑音の強度 sg,sb に対し Q00=sg*dt+sb*dt^3/3、Q01=-sb*dt^2/2、Q11=sb*dt。独立な倍精度解析参照 v=b*T^2+sg*T+sb*T^3/3。絶対座標の v=Poo-C（このfixtureでは Poc=Pcc=C）、相対座標の v=Pdd を比較。後者は初期0から伝播し、失われた絶対Pを事後変換するのではない。
白色化された相対観測 H=[-h,+h], h=1/sqrt(R) の scalar/rank1 について S=1+h^2*v。現行ヘッダと同様に絶対PからFP32積和で U=P*H^T を求めてから S を加算、相対座標では U=h*v。L=sqrt(S) を用いたNIS、相対方向の gain（U/S）を比較。観測cloneは伝播終端で作成すると仮定。現行12状態の全観測・reset・commitを実行する試験ではない。

## 試験と結果
tests/gyro_relative_innovation_model.js (commit c9beefd01dc3a81e63df91e00ca5d8d045eb0cf7, blob c3de4df1f7b7c8435586168e6b7935dde1aa7287)。V8 Math.fround、FMAなし。200/1000Hz、10/50/100ms、C=1e-4/.01/1、b=0/1e-10/1e-6、sg=0/1e-12/1e-8/1e-5、sb=0/1e-10。432条件（正の解析分散414）、13824 step。R=1e-12/1e-8/1e-4、1296観測条件、理論NIS約3/5の2入力ずつ、仮ゲート3.84（校正値でない）。dt,b,sg,sb,hはFP32に丸め、解析解は丸め入力から倍精度で計算。Q生成の中間演算はdouble。時間blockはFP32でdt累積とQ合成、終端1回適用。1 block全区間とし#243の固定K4/8/16の運用再現ではない。相対方式の暫定相対誤差3e-5以下、ゲート一致、ゼロ雑音fixtureと絶対方式の反例のassertは全PASS。Node CLI未実行。

|方式|正の分散が0以下 (414中)|最大v相対誤差|最大S相対誤差|ゲート不一致 (2592中)|最大相対gain誤差|
|---|---:|---:|---:|---:|---:|
|絶対逐次|276|1|0.9999990|272|1|
|絶対block|206|1|0.9999091|140|1.38417|
|相対逐次|0|1.17318e-6|8.03187e-7|0|1.19191e-6|
|相対block|0|1.30496e-6|1.34191e-6|0|1.31634e-6|

全方式でS非正/非有限は0。ゲート一致は有限性だけでは保証できない。例: 1kHz/100ms/C=.01/b=0/sg=1e-8/sb=0/R=1e-12。解析v=1.00000004e-9 rad^2、S=1001.00004。絶対逐次 v=0, S=1。絶対block v=9.31323e-10, S=977.5625（Uの積和にも桁落ち）。相対逐次/相対block v=1.00000008e-9, S=1001.00006。観測雑音はストレス試験用仮定でありGC0308の実測雑音でない。単軸静止・独立biasの構造を意図的に使用、3D回転・異なる接空間・相関観測・非線形reset・姿勢精度は未検証。

## 資源と判断
相対座標を最初から用いれば、この単軸の2x2対称部分（3 float=12B）には絶対座標と同じ主要伝播3乗算+6加算/stepを使用可能。独立した診断sidecarとして追加する場合は3軸を独立扱いで36B payload、3軸合計9乗算+18加算/IMU step、1kHzで9000乗算+18000加算/s（係数・管理・観測処理別、理論）。仮に各算術1cycleなら240MHz片コア0.01125%、2コア合計0.005625ポイント、実機測定ではない。軸間相関を欠くためsidecarを一般3D更新に使わない。フル状態の座標変換なら12x12 FP32 Pは576BのままだがF/H/Q/reset・clone寿命とgaugeを一貫して再導出する必要あり、計算費用不明。事後のdouble化やJoseph式だけでは格納時に失った分散を復元できない。今回本番追加RAM/CPU/画像バッファ0、研究のみ、任意jitterやゲート変更を採用しない。

## 一次資料
- https://authors.library.caltech.edu/records/enrkd-zam24 (Roumeliotis/Burdick 2002, relative state measurements / cross correlation, 公開abstract)
- https://arxiv.org/abs/1711.02508 (Solà 2017, ESKF, 公開abstract)
- https://docs.m5stack.com/ja/core/AtomS3R-CAM (公式ハードウェア仕様)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c25c5ebc1f63cb15fde6da0b807c3f88c36cc9dc/include/clone_joseph_update.hpp (blob 3ce19512317ee7b150ca07fc89416361656a25ee)
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/c25c5ebc1f63cb15fde6da0b807c3f88c36cc9dc/include/clone_block_propagation.hpp (blob e2b5dad85a6fd6177472cdb54abe0b1254498877)
外部コードコピーなし。

## 次
3Dの相対誤差座標とgauge整合性・clone生成/観測/reset境界での変換を解析、同じH/S/NISと独立double参照で比較し、必要なら平方根/因子化も比較。#242 atomic D/F取得・cache stage、#243/#244 C++、cycle/WCET、owner確定/backlog/最低視覚頻度、#225/#223/#216/#217/#207統合、実機。基本方針・本番・CIは変更しない。
