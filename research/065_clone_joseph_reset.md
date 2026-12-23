# 065: 12状態cloneのJoseph共分散更新と右誤差reset
2026-12-23 JST。開始main 7faee02adefd59ebb6c0f16343d2bf3983439188。README/AGENTS/PROJECT_POLICY/TINY_NN、進捗索引、061/064を再確認。064 CI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51273595671 全22 job success（host・ESP32比較env）。実機未接続。

## 問い・原典
https://arxiv.org/abs/1711.02508 (Solà 2017, right perturbation, right Jacobian, Joseph form, ESKF reset)。外部コード移植なし。061の12状態構成で、観測が強い時のFP32共分散消失を避け、注入後の姿勢・clone間の交差共分散を維持できるか。

## 設計
状態順 [現在姿勢右誤差, gyro bias, 参照姿勢右誤差, 観測時刻姿勢右誤差]、各3次元。061のH=[0,0,B D C,-B C]、rank r=1..3、白色化後R=I_r。U=P H^T, S=H U+I, CholeskyでS K^T=U^Tを解く。Pはclone生成直後に特異でも正常でありPの逆行列を使わない。NIS=z^T S^-1 zを先に評価。閾値は実画像校正前の診断のみ、試験のgate=12は棄却経路専用の暫定値。棄却時に姿勢/bias/Pを変更しない。採用時 dx=K z、A=I-KH、Pj=A P A^T+K K^T。対称化だけではPSDを保証しない。
右誤差注入 R_i^+=R_i Exp(dx_i)、b^+=b+dx_b、reset写像 Log(Exp(-dx_i) Exp(e_i)) のe_i=dx_iにおける微分は J_r(dx_i)=I-(1-cos t)/t^2 [dx_i]x+(t-sin t)/t^3 [dx_i]x^2, t=||dx_i||。近ゼロでは係数1/2-t^2/24, 1/6-t^2/120等。G=diag(Jr_current,I3,Jr_ref,Jr_obs)、Pnew=G Pj G^T。姿勢3ブロックを全て変換する。biasだけ恒等。有限値・補正角上限・S因子・出力チェック後にatomic commitする設計候補。初期の同時刻cloneは完全相関、独立雑音を足さない。

## 時刻契約案（未実装）
- clone IDはepoch/画像sequence/参照世代/単調時刻に結合。候補の線形化姿勢対Dと外部校正revisionも保存する必要あり（既存TimedVisualCandidateにはDがない）。
- 観測時刻t1でcloneを作るには、IMUイベント間の適切な補間と共分散伝播、または履歴からの相関再構成が必要。カメラ取得通知が遅い場合に現在姿勢をt1としてコピーしない。現行driver timestampは露光中心ではない。
- 初期案は同時に未処理観測1件まで。参照bankのcommit/失敗とclone寿命を同期し、旧参照を上書きする前に候補の採否を確定。epoch変更・期限超過・世代不一致・重複・線形化不一致は補正しない。棄却時の推定状態不変と、ticket消費/参照解放は別契約。既存の参照更新挙動を変更する前に別診断で検証。
- t2現在へはPの交差共分散で補正し、Hに現在姿勢を入れない。補正後の参照昇格は観測cloneの対応する行列ブロックを保持し、不要cloneをmarginalize（該当行列ブロックの選択）。同一画像再利用による測定雑音相関、FEJ時系列整合性は未解決。

## ホスト試験
tests/clone_joseph_reset_model.js (commit 45990aaafaefcd313a851576358a78fbff5f3885)。seed65001。JS実行環境で600合成12状態、rank1..3、観測行scale1/30/300、共通姿勢SD .001/.01/.1rad、同一座標軸のclone因子で生成したPとbias相関。Math.froundで積/和/solveを丸めるFP32模擬（reset三角関数係数はdouble、実機FMA/コンパイラとは異なる）。同じ丸め入力のdouble Josephと比較。固有値はdouble Jacobi反復。3605 checks PASS。
- resetのQuaternion中心差分（eps=1e-6rad、各成分±.2rad）と厳密Jrの最大絶対差 5.673325e-11。
- FP32 reset後Pとdouble Pの最大要素差 / double P最大絶対要素の最大 2.801754e-7。
- reset後Joseph最小固有値 4.160421e-7、reset前簡易式最小 4.160424e-7。両方とも600条件では負固有値なし。これらの最小値は異なるreset段階のため優劣の直接比較には使わない。
- 同軸共通world回転のH N=0、600異常innovationでP参照とdx不変、同時刻完全相関cloneの相対観測でdx=0かつP不変。
- スカラー強観測反例（P=1,R=1,H=h、FP32）:
|h|簡易 (1-KH)P|Joseph|double理論|
|---:|---:|---:|---:|
|100|9.995699e-5|9.999000e-5|9.999000e-5|
|1000|1.013279e-6|9.999990e-7|9.999990e-7|
|10000|0|9.999999e-9|9.9999999e-9|
|100000|0|9.999999e-11|9.999999999e-11|
簡易式では情報が強い場合に分散が丸めでゼロになった。Josephはこの例で非ゼロを維持。一般のFP32 PSD保証ではない。600条件は同軸固定線形観測であり、実画像・姿勢時系列の精度やNEES、非線形遅延、gate閾値の妥当性を実証しない。

## 資源
P 576B、U/K各144B、S 36B、dx 48B。密行列A/AP/Pj各576B、別reset出力576Bを全て確保する保守的な素朴実装は、これらとPを合わせ3252B（H144B、Cholesky領域、G、姿勢、スタック別）。Gを密格納せず3x3ブロックで左右変換すれば追加画像0B。主要密積の上界 MAC: U432,S108,KH432,APおよびAPA^T3456,KK^T432,3姿勢ブロックreset648=5508。solve、dx、NIS、対称化、伝播、三角関数、メモリ費用別。仮に追加10万cycle/観測なら240MHz片コア0.417ms、10Hz全体0.208%、30Hz0.625%。実機測定なし。高周期伝播の費用は別で、低ランク更新最適化は次回以降。

## 次回
固定容量C++の12状態Joseph/reset計算部品を独立実装し、非単位座標系、rank1..3、完全相関clone、異常入力、棄却時無変更のホスト回帰。必要に応じ高周期伝播のブロック構造最適化。時刻契約の状態遷移モデル、実機校正・真値・負荷は未検証。今回は既存ファーム、CI、基本方針変更なし。