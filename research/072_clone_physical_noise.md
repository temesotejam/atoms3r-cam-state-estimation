# 072: 物理gyro雑音の離散Q — 等方モデルの低負荷級数
2026-12-24 JST。開始main fdc7b3844e17bdee2b4999375e57ad593b444388。README、AGENTS、PROJECT_POLICY、TINY_NN、進捗索引、071、clone_block_propagation.hppを確認。071 CI [全22 job成功](https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51353242700)。実機未接続。

## 問いと出典
合成Qを、連続gyro白色雑音とbias random walkから生成する。Kalibrの雑音モデル https://github.com/ethz-asl/kalibr/wiki/IMU-Noise-Model/24653791f8e0f257117743a3855c6fdc2c565704 （wiki固定revision）、OpenVINS https://docs.openvins.com/propagation_analytical.html 、Solà https://arxiv.org/abs/1711.02508 （右誤差規約は071に従う）。外部コード移植なし。M5Stack公称240MHz×2 https://docs.m5stack.com/ja/core/AtomS3R-CAM 。

## 導出（理論、一定補正角速度・等方独立連続白色雑音）
右誤差の連続系 e_dot=-[omega]x e-db-ng, db_dot=nb。密度二乗 sg2, sb2（Kalibrの連続時間規約; 離散サンプル分散と混同しない）。dt>0、phi=omega*dt, X=[phi]x, t=|phi|^2<=1。遷移のbias列 B(s)=-s*Jr(omega*s)。Q=∫ exp(Fs) diag(sg2 I,sb2 I) exp(Fs)^T ds。gyro白色雑音は等方かつ回転直交なのでQttにsg2*dt*Iを厳密加算。biasのみの無次元行列 M=[T C;C^T I] を作り、Qtt=sg2*dt I+sb2*dt^3*T, Qtb=sb2*dt^2*C, Qbb=sb2*dt*I。cloneには直接Qを加えない。

T=I/3+c X^2, C=-I/2+a X-b X^2。a=(1-sin(r)/r)/r^2, b=(1/2-(1-cos(r))/r^2)/r^2, c=(1/3-2a)/r^2, r=sqrt(t)。X^2=phi phi^T-t I。r=0の極限を含む安定なHorner級数：a=1/6-t/120+t^2/5040-t^3/362880+t^4/39916800, b=1/24-t/720+t^2/40320-t^3/3628800+t^4/479001600, c=1/60-t/2520+t^2/181440-t^3/19958400+t^4/3113510400。三角関数・除算不要（係数は定数）。厳密積分はGramでPSD。級数/FP32版は厳密PSD保証ではないため、数値範囲と境界の別検証が必要。

ゼロrate厳密式: Qtt=sg2 dt I+sb2 dt^3 I/3, Qtb=-sb2 dt^2 I/2, Qbb=sb2 dt I。1軸biasのみの正規化det=1/12。単一中点のGramはdet=0、角度分散1/4（正解1/3より25%過小）。biasの連続変動を単一サンプルに置換しない。

## 合成試験
tests/clone_physical_noise_model.js。JS実行環境、seed72001、角度9条件×60方向、dt 1/5/10/100ms、sg2/sb2は独立対数一様10^-12〜10^-4（実センサ値ではない）。FP32丸めを各積和で模擬。独立double参照はB(u)の15項行列級数の各積を解析積分（Rodrigues閉形式は不使用）。無次元T/CのFrobenius相対誤差、Cholesky pivot、物理スケールFP32往復を比較。結果:
```json
{
  "count": 540,
  "physicalCases": 2160,
  "maxT": 6.589959782085273e-8,
  "maxC": 3.02193692166855e-8,
  "minP": 0.24999996137017977,
  "zeroT": 0.04119588846707633,
  "zeroC": 0.27207097083223375,
  "maxScaled": 9.975382028086295e-8,
  "minScaled": 0.25000535644040056,
  "zeroExactDet": 0.08333333333333333,
  "midpointDet": 0
}
```
minP/minScaledは正規化行列のCholeskyの平方根前対角pivot最小値（固有値ではない）。1radでゼロrate近似を使うとCの誤差が大きい。物理スケール全体相対誤差は白色雑音の大きいケースで小さいbias blockの誤差を隠しうるため、別途T/Cを比較した。合成試験であり実姿勢精度ではない。密度0、極端なunderflow/overflow、非等方、温度/帯域/実機静止ログは今後。

## 資源と選定
級数候補は3本×4 Horner MAC=12 MAC、phi外積上三角6積、T上三角6要素・C9要素の組立（CのX項とX^2項）、Qスケーリングと検査のみ。6x6 Q144Bは071既存、phi3/t/係数3/スケール3の計40Bを局所scalarの設計目安とし、実stackは未測定。追加画像バッファ0、固定容量C++なら動的確保不要。仮に追加2000cycle/stepなら8.33us/片コア、200/400/1000Hzで2コア合計0.0833/0.1667/0.4167%。実測でない。等方モデルは軸別雑音が必要な場合の代替でなく、まず基準実装として比較する。実機BMI270のdensityとrandom walkは静止ログ・設定帯域・温度に基づき決定し、公称精度を密度として使用しない。

## 次回
固定容量C++物理Q（入力検査・ゼロ雑音・棄却出力不変・極限スケール・既存伝播と合成長時間回帰）。D/C snapshot、nominal transaction、worker回収、実機診断も継続。基本方針とファームは変更なし。
