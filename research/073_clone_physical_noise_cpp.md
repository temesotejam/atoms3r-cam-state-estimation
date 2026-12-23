# 073: 固定容量C++物理gyro Q とブロック伝播回帰
2026-12-24 JST。開始main ad37724f52f76499cb58cf2046589f0660cf5573。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、072、071実装とCIを確認。072 push CI成功（run 51367676410）。実機未接続。
 
## 問いと設計
072の等方連続白色雑音とbias random walkの離散Qを、既存CloneProcessNoiseへ直接出力できるか。右誤差、補正角速度rad/s、dt秒、sg2/sb2は連続密度の二乗（離散サンプル分散ではない）。参照: [Kalibr wiki固定revision](https://github.com/ethz-asl/kalibr/wiki/IMU-Noise-Model/24653791f8e0f257117743a3855c6fdc2c565704)、[OpenVINS analytical propagation](https://docs.openvins.com/propagation_analytical.html)、[Solà](https://arxiv.org/abs/1711.02508)、[M5Stack](https://docs.m5stack.com/ja/core/AtomS3R-CAM)。外部コード移植なし。072の式を維持。dt<=0.1、|omega dt|<=1、非負有限密度、正のスケールが16*FLT_MIN未満なら保守的に拒否、white+s3有限を先に検査。極端な小さい入力を黙ってゼロにしない方針。ただしFTZ時の入力自体・微小off-diagonal丸めは未検証。棄却時出力不変、両密度ゼロなら全Qゼロ。PSDの厳密なFP32保証ではない。
 
## ホスト回帰
g++ 14.2.0, C++11, -O2 -Wall -Wextra -Werror -ffp-contract=off; ASan/UBSanも成功。ローカルGit DNS失敗につき、取得した071 block関数を転記、Josephの同一CloneCovariance型のみの最小ヘッダ使用。完全なrepo統合はCI待ち。新header/testのローカルblobは e1387be8c55aaa52965a8f0634495f6f805ed977 / bb4c6cf1826826f3f1aa75ccdea6e401c94e0de8。
独立double参照はB(u)の14項行列級数を128分割Simpson積分。seed73001、4 dt×5回転量×40方向、合成密度二乗1e-12〜1e-4、一方の密度ゼロも含む。800条件、各3x3ブロック相対Frobenius誤差最大1.58285563e-7、bias正の条件で対角正規化Cholesky pivot最小0.249999922。ゼロ・NaN・負密度・大回転・微小スケール棄却で出力不変を検査。6/9/12状態それぞれ3000 step（dt5ms、15秒、一定回転）の密double伝播比較、Qは独立積分、Fは同じFP32遷移値を参照側でも使用し遷移誤差は分離。最大相対Frobenius差4.69851882e-5。clone初期は独立対角、相関clone/長時間更新との交互試験は今後。実機精度ではない。
 
## 資源
既存Q 144Bを再利用（ホストsizeof確認）、追加画像0B、動的確保なし。3本4段Horner=12主要MAC、スケール生成・対称行列組立・検査を別途含む。定数除算はコンパイラ定数畳み込み想定。局所v/t/係数/スケール/3x3 skew等はソース上およそ80B以上、実stackは未測定。仮定2000cycle/stepなら240MHz片coreで8.33us、2core合計負荷200/400/1000Hzで0.0833/0.1667/0.4167%。実測でない。BMI270密度・温度・帯域・FTZ・ESP32時間は未検証。
 
## 次回
nominal姿勢と共分散の原子的な伝播・時刻更新を設計し、異常時の全状態不変を検証。D/C immutable snapshot、worker回収、長時間の補正交互回帰、実機診断。基本方針と既存ファーム変更なし。
