# 084: 実C++連続融合に対するFP32 gauge射影のtest-only接続
2026-12-24 JST。開始main 4a261bafa0745b0367211aa7505bcd86bc0936a9。README、AGENTS、PROJECT_POLICY、TINY_NN、調査索引、079、083、実3D回帰、射影・物理伝播・視覚commit・Joseph・視覚ヤコビアン、CIを確認。083のCI https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51490265170 は22/22ジョブ成功。

## 問いと実装
独立した083の射影を実F/K/resetとclone寿命管理に接続したとき、FP32で観測できない全体回転の漏れを抑制できるか。重力・地磁気観測なしの回転モデルの3自由度gaugeであり、一般VINSの4自由度gaugeと異なる。参考: https://docs.openvins.com/fej.html と https://arxiv.org/abs/1711.02508 。FEJそのものではない。
既存079の任意軸C++試験を基に別試験を作成。単一翻訳単位だけで実finishClonePairAtomicのJoseph呼び出しを差し替えるtest seam。実行経路は、実H→射影→実Joseph→実nominal注入/reset/clone昇格。src/includeの既存実装・基準テストは不変。本体でこのマクロ方式を使用しない。
Nを12×3 floatで保持。実Fでcurrentを伝播、撮影時に複製、実際に使用したHで(I-KH)N、姿勢3ブロックのJrでreset、昇格時にobservation→reference、無効cloneは零に戻す。残差と白色化Rは不変。rank棄却または相対H変化>1%ならJosephに進まずskip（閾値は暫定、採用根拠ではない）。基底欠損の注入は試験経路のみ。輸送Nの直交化はHの射影時だけでN自体を再定義しない。

## 追加回帰の設計（未実行）
200Hz IMU、10Hz画像相当、通常10ms/期限切れ55ms、10.055秒、各2011 step、100画像。既存と同じ合成任意軸真値・固定gyro bias・非単位camera外部回転。基準/射影/射影+frame13 rank故障の3本、計6033 step、正常2本は各80採用/9skip/5invalid/6seed、故障本は79採用/10skipを期待。棄却時のPは観測昇格のみ、現在姿勢とbias不変、revision不変を検査。毎stepの対称性、非負対角、非活性領域零、jitter付きCholesky、時刻保持も既存検査を継承。
判定候補: 射影後の||HN||_F/50 <3e-6、基準の1/10未満、相対H変化<1%、基準との最終姿勢誤差差<0.002 rad、bias誤差差<0.001 rad/s。これは期待条件で測定結果ではない。合成無雑音の短時間試験であり統計整合性や実画像精度を保証しない。ローカルgitはDNS解決不能、今回のC++コンパイル/実行は未確認。CIへ追加し結果待ち。

## 資源試算
N 144B、Fによるcurrent輸送54 MAC/IMU step、姿勢reset 81 MAC/画像、密なHNとK(HN) 54+108 MAC/画像、計243 MAC/採用画像。MGS2は083の234主要MAC/画像。200Hz・30Hzなら合計25,110 MAC/s（採用率100%仮定）。10cycles/MAC、240MHz×2に対し0.05231%、平方根/除算/検査/転送/追加診断を除く。Nの保持144B、局所N_cコピー72B、候補H72B、MGS2内部144B、計432B（輸送一時36Bや診断、実stack別、排他的再利用余地あり）。試験のPバックアップは検証専用で本体設計には加算しない。追加画像バッファ0B。実装は試験のみで実際の製品追加負荷0。公式公称仕様 https://docs.m5stack.com/en/core/AtomS3R-CAM 。

## 次
新CIのhostログから数値を確認し必要なら修正。長時間・雑音付き3D NEES/NIS、実画像innovation相関、共有特徴寿命・worker接続を進める。生産ownerではNのcommit/棄却/epoch resetをPと同じ原子処理として設計する。基本方針変更なし、実機未接続。
