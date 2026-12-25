# 128: 固定容量C++公開専用姿勢replayと既存gyro履歴の接続

2026-12-26 JST。開始main 0400515199311b51b2011d4327f76a4d183867ab。README/AGENTS/PROJECT_POLICY/TINY_NN/調査索引/127/実履歴・atomic nominal・lifecycle・visual commitを確認。127途中コミットのCI (https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51856633979) は24/24成功、最終索引コミット自体のpush runは取得できず。今回の新規C++は未実行。

## 問い・実装
遅延ownerの状態を変更せず、実履歴の最新時刻へ姿勢だけを再伝播する最小API。既存CloneGyroHistory::advanceの二巡coverage検査・補間・欠落判定とcloneNominalCandidateの右乗算多項式を再利用。latestTime(epoch,stamp)を追加し、別の時刻キャッシュやwall時刻を終点にしない。count>=2を既存advanceと揃える。毎回q/bias/revisionを採取して再積分するため、bias変更でもキャッシュ失効管理なし。ゼロ区間は局所qを正規化。履歴・clockはconst、P/clone/transportには触れない。ownerが整合したanchorを採取すること、別coreへ全snapshotを一括公開することが呼出側契約。

失敗はinvalid_anchor / invalid_time / stale_sample / history（詳細GyroHistoryStatus）として返し、qとメタデータは全てゼロ。部分再積分が成功した後に失敗しても部分値を公開しない。成功時のみepoch/revision/anchorUs/sampleUs/ageUs/qが有効。呼出側は失敗結果も公開して古いvalidを残さない。未来外挿、現時刻共分散、位置、絶対Yaw、IMU-only fallbackは実装外。履歴容量16のまま。

## 回帰計画（コード追加、未実行）
seed 0x128cafe、2400条件×2 bias、200/400Hz相当のjitter付き24標本から16標本ringの上書き・任意途中anchor・非可換3軸±8 rad/sを入力。独立doubleの三角関数Expと区間補間を使い、4e-6 radを離散解との差の暫定閾値とする（実測精度ではない）。同一anchor/bias再呼出とrevision更新、epoch/不足/未来/鮮度境界/不正設定/gap/後半のapply失敗/NaN/上書き/逆区間を検査。既存host CIに追加。ローカルgitはDNS解決不可のため実C++ビルド未確認。合成条件の閾値はテスト設計であり成功結果ではない。

## 資源試算
snapshotはuint64_t 5個=40B、Quat 16B、enum 2個=8Bで通常の4/8B整列ABIなら64B（sizeof未確認）。既存history 16標本、追加画像/永続履歴/ヒープ/タスク=0。局所q/candidate各16B、呼出スタック全体は未測定。最大15 nominal step/出力、200Hzなら3000 step/s。各1000 cycles仮定で240MHz×2全体0.625%、片core1.25%。coverage二巡最大30区間訪問/出力、6000訪問/s。追加整合コピー、RTOS、OS、履歴更新などは含まない。各stepの実命令時間・RAM・姿勢精度は未測定。固定容量と毎回再計算を優先し、測定後に増量/キャッシュ/事前積分を比較する。

## 一次資料
- https://docs.m5stack.com/ja/core/AtomS3R-CAM （240MHz dual core、最大30fps）
- https://arxiv.org/abs/1512.02363v3 （SO(3) preintegration、bias Jacobian。今回は近似bias補正を導入しない）
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/0400515199311b51b2011d4327f76a4d183867ab/include/clone_atomic_propagation.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/0400515199311b51b2011d4327f76a4d183867ab/include/clone_gyro_history.hpp
- https://github.com/temesotejam/atoms3r-cam-state-estimation/blob/0400515199311b51b2011d4327f76a4d183867ab/include/clone_visual_commit.hpp

## 次
新host CIの結果確認と修正、実ownerの整合anchor取得および別coreへの固定長snapshot公開（失敗invalid含む）、200Hz周期・最新gyro鮮度・anchor遅延の計測、16標本不足率の評価、長時間3D雑音付きIMU-only比較。基本方針と本番firmwareは変更なし。実機未接続。
