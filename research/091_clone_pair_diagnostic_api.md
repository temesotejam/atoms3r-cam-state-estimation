# 091: 実owner向けの同一ticket診断出力API
2026-12-24 JST。開始main 2322932b7ceea040ee0e303e48e749168e2aa0e5。README、AGENTS、PROJECT_POLICY、TINY_NN、研究索引、090、既存lifecycle/Joseph/axes/visual commitを確認。
## 090のCI結果（実ホスト試験）
https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51554509978 全22ジョブ成功。https://github.com/temesotejam/atoms3r-cam-state-estimation/actions/runs/51554509978/job/159334310144 のログで20frame、Joseph 14回、13採用/4skip/1invalidate/2seed、前後ペアX=9/7、Y/Z=7/5、独立batch照合PASSを確認。rhoは合成配線fixtureの記述統計であり実画像の相関ではない。
## 問いと変更
test seamを製品に持ち込まず、実際の単一owner commitからQRのBとゲート前S,z,NISおよび厳密な64bit ticketを同時取得できるか。背景: OpenVINS https://docs.openvins.com/update-compress.html と https://docs.openvins.com/update-null.html （2026-12-24閲覧）、疎な観測圧縮と同じ行変換の原則。外部ソースのコピーなし。原典commit未固定。
include/clone_visual_commit.hppの共通実装に任意の出力を追加。既存finishClonePairAtomicの関数型・既定期限・計算経路を保持し、finishClonePairAtomicWithDiagnosticを追加。診断ありのときだけ既存Josephの任意snapshotを使用。同じrowからB、同じowner snapshotからticketをコピーする。rank>0は有効な事前innovation（S,z,NIS）の存在を意味し、補正採用を意味しない。rank==0なら全メンバーを初期化、unmatched/invariantでも旧診断は残さない。unmatchedを欠測として消費しない。matched skip/invalidateで診断なしならownerの正しいpending frameに対する欠測として扱う。epoch/cal/物理軸/正規化ID管理と64→32bit Lag IDの安全な対応は上位ownerの責務。画像workerや並行queueはまだ接続しない。
## 回帰設計（新規未実行）
tests/clone_pair_diagnostic_host.cppは090の20frame配線fixtureを再利用し、マクロなしで実APIを呼ぶ。各pairで同じpriorを複製した旧APIとstatus、P、全nominal、bias、revision、時刻/referenceSeq、補正結果を比較。rank/ゲート/期限/NaN/revision/古い結果・Bの一致・再利用出力のクリア、物理軸と独立scalar参照、Lagと独立batchを検査。期待値は090と同じ。既存090試験も維持。試験のP複製はテスト専用。ローカルgitはDNS解決不能、今回の新C++試験はCIで検証する（未実行）。
## 資源（理論値）
ticket 7×uint64=56B、innovation 56B、B 36B、計148B（padding前、8B整列なら152B、実sizeofはCI待ち）。診断なしは追加の永続保持領域不要。既存S算出を再使用し追加行列MAC 0、最大9 floatのBコピーと7 uint64のticketコピー。30Hzで最大2760B/sのB+ticket有効データコピー、初期化・S保存・ログ・実際のバス転送は別。物理軸復元とLagは090の理論予算を維持、ticketを含む全体の主要領域は二重集計で584〜596B（padding別）。追加画像バッファ0。実機CPU/stack/遅延は未測定。公式 https://docs.m5stack.com/en/core/AtomS3R-CAM 。
## 未確認と次
新CI、実機、実画像、並行worker、校正変更時の集計ID、長時間雑音付き3D NEES/NISは未確認。今回のAPIは既存ファームウェアからまだ呼ばれず、従来経路は維持。次はCI確認、ownerでの診断集計（正しい欠測とepoch/cal ID）、画像workerへの接続、実機比較。方針変更なし。
